#include "display.h"
#include "board.h"
#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <lvgl.h>
#include <esp_heap_caps.h>

static Arduino_DataBus* bus = nullptr;
static Arduino_GFX* panel = nullptr;
static Arduino_Canvas* canvas = nullptr;

static lv_disp_draw_buf_t drawBuf;
static lv_disp_drv_t dispDrv;
static lv_indev_drv_t indevDrv;

static volatile uint32_t lastActivity = 0;
static uint8_t targetPct = 70;
static float curDuty = 0;
static bool rot180 = false;
static bool swallowTouch = false;  // Beruehrung, die nur das Display aufweckt
static bool touchDown = false;

#define BL_FREQ 10000
#define BL_RES 10
#define BL_MAX ((1 << BL_RES) - 1)

static void flushCb(lv_disp_drv_t* drv, const lv_area_t* a, lv_color_t* px) {
  int32_t w = a->x2 - a->x1 + 1;
  int32_t h = a->y2 - a->y1 + 1;
  canvas->draw16bitRGBBitmap(a->x1, a->y1, (uint16_t*)px, w, h);
  if (lv_disp_flush_is_last(drv)) canvas->flush();
  lv_disp_flush_ready(drv);
}

static bool readTouchRaw(int& x, int& y) {
  static const uint8_t cmd[11] = {0xb5, 0xab, 0xa5, 0x5a, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00};
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(cmd, sizeof(cmd));
  if (Wire.endTransmission() != 0) return false;
  uint8_t d[8] = {0};
  if (Wire.requestFrom((uint8_t)TOUCH_ADDR, (uint8_t)8) != 8) return false;
  for (int i = 0; i < 8; i++) d[i] = Wire.read();
  if (d[0] != 0 || d[1] == 0 || d[1] > 5) return false;
  int rx = ((d[2] & 0x0F) << 8) | d[3];
  int ry = ((d[4] & 0x0F) << 8) | d[5];
#if TOUCH_SWAP_XY
  int t = rx; rx = ry; ry = t;
#endif
#if TOUCH_INVERT_X
  rx = LCD_W - 1 - rx;
#endif
#if TOUCH_INVERT_Y
  ry = LCD_H - 1 - ry;
#endif
  if (rx < 0) rx = 0;
  if (rx >= LCD_W) rx = LCD_W - 1;
  if (ry < 0) ry = 0;
  if (ry >= LCD_H) ry = LCD_H - 1;
  // Panel hochkant -> Oberflaeche quer
  if (!rot180) {
    x = ry;
    y = LCD_W - 1 - rx;
  } else {
    x = LCD_H - 1 - ry;
    y = rx;
  }
  return true;
}

static void touchCb(lv_indev_drv_t* drv, lv_indev_data_t* data) {
  static uint32_t lastSeen = 0;
  static int lastX = 0, lastY = 0, jumps = 0;
  int x, y;
  bool pressed = readTouchRaw(x, y);
  uint32_t now = millis();
  if (pressed) {
    // Einzelne Ausreisser (Sprung um viele Pixel) verwerfen
    if (touchDown && (abs(x - lastX) > 70 || abs(y - lastY) > 70) && jumps < 1) {
      jumps++;
      x = lastX;
      y = lastY;
    } else {
      jumps = 0;
    }
    lastSeen = now;
    lastX = x;
    lastY = y;
  } else if (touchDown && now - lastSeen < 70) {
    // kurze Aussetzer des Touch-Chips ueberbruecken, sonst entstehen Doppel-Tipper
    pressed = true;
    x = lastX;
    y = lastY;
  }
  if (pressed) {
    bool wasOff = curDuty < 0.5f && targetPct == 0;
    if (!touchDown && (wasOff || curDuty < 0.5f)) swallowTouch = true;  // Display war aus
    touchDown = true;
    lastActivity = millis();
    if (swallowTouch) {
      data->state = LV_INDEV_STATE_REL;
      return;
    }
    data->point.x = x;
    data->point.y = y;
    data->state = LV_INDEV_STATE_PR;
  } else {
    touchDown = false;
    swallowTouch = false;
    data->state = LV_INDEV_STATE_REL;
  }
}

void displayBegin() {
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, LOW);

  bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCK, LCD_D0, LCD_D1, LCD_D2, LCD_D3);
  panel = new Arduino_AXS15231B(bus, GFX_NOT_DEFINED, 0, false, LCD_W, LCD_H, 0, 0, 0, 0,
                                axs15231b_320480_type1_init_operations,
                                sizeof(axs15231b_320480_type1_init_operations));
  canvas = new Arduino_Canvas(LCD_W, LCD_H, panel, 0, 0, 0);
  if (!canvas->begin()) Serial.println("Display konnte nicht gestartet werden");
  canvas->setRotation(rot180 ? 3 : 1);
  canvas->fillScreen(0x0000);
  canvas->flush();

  Wire.begin(TOUCH_SDA, TOUCH_SCL);
  Wire.setClock(400000);

  ledcAttach(LCD_BL, BL_FREQ, BL_RES);
  ledcWrite(LCD_BL, 0);

  lv_init();
  const uint32_t bufPixels = SCR_W * 40;
  lv_color_t* buf = (lv_color_t*)heap_caps_malloc(bufPixels * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!buf) buf = (lv_color_t*)heap_caps_malloc(bufPixels * sizeof(lv_color_t), MALLOC_CAP_SPIRAM);
  lv_disp_draw_buf_init(&drawBuf, buf, nullptr, bufPixels);

  lv_disp_drv_init(&dispDrv);
  dispDrv.hor_res = SCR_W;
  dispDrv.ver_res = SCR_H;
  dispDrv.flush_cb = flushCb;
  dispDrv.draw_buf = &drawBuf;
  lv_disp_drv_register(&dispDrv);

  lv_indev_drv_init(&indevDrv);
  indevDrv.type = LV_INDEV_TYPE_POINTER;
  indevDrv.read_cb = touchCb;
  lv_indev_drv_register(&indevDrv);

  lastActivity = millis();
}

void displaySetRotation180(bool r) {
  if (r == rot180 || !canvas) return;
  rot180 = r;
  canvas->setRotation(rot180 ? 3 : 1);
  lv_obj_invalidate(lv_scr_act());
}

void displaySetTarget(uint8_t pct) { targetPct = pct > 100 ? 100 : pct; }

void displayWake() { lastActivity = millis(); }

uint32_t displayIdleMs() { return millis() - lastActivity; }

bool displayTouchActive() { return touchDown; }

void displayLoop() {
  lv_timer_handler();

  // Helligkeit sanft angleichen (Gammakurve, damit kleine Werte fein abgestuft sind)
  static uint32_t lastFade = 0;
  uint32_t now = millis();
  if (now - lastFade >= 15) {
    lastFade = now;
    float target = 0;
    if (targetPct > 0) {
      target = powf(targetPct / 100.0f, 1.8f) * BL_MAX;
      if (target < 1) target = 1;
    }
    float diff = target - curDuty;
    if (fabsf(diff) < 1.0f) curDuty = target;
    else curDuty += diff * 0.12f + (diff > 0 ? 0.5f : -0.5f);
    if (curDuty < 0) curDuty = 0;
    if (curDuty > BL_MAX) curDuty = BL_MAX;
    ledcWrite(LCD_BL, (uint32_t)(curDuty + 0.5f));
  }
}
