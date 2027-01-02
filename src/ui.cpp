// Oberflaeche des Nachtweckers (LVGL 8.3)
// Bereiche: Start, Radio, Wecker, Einstellungen
// Vollbild: Wecker bearbeiten, Wecker klingelt, Nachtansicht
#include "ui.h"
#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif
#include "app.h"
#include "board.h"
#include "radio.h"
#include "alarms.h"
#include "weather.h"
#include "climate.h"
#include "net.h"
#include "display.h"
#include <lvgl.h>
#include <stdarg.h>

LV_FONT_DECLARE(nw_font_12);
LV_FONT_DECLARE(nw_font_14);
LV_FONT_DECLARE(nw_font_16);
LV_FONT_DECLARE(nw_font_20);
LV_FONT_DECLARE(nw_font_28);
LV_FONT_DECLARE(nw_font_40);
LV_FONT_DECLARE(nw_gclock_100);
LV_FONT_DECLARE(nw_gclock_118);
LV_FONT_DECLARE(nw_gclock_168);
LV_FONT_DECLARE(nw_gclock_212);
LV_FONT_DECLARE(nw_font_32);
LV_FONT_DECLARE(nw_icon_18);
LV_FONT_DECLARE(nw_icon_24);
LV_FONT_DECLARE(nw_icon_40);

// Symbole (Font Awesome)
#define IC_CLOCK "\xEF\x80\x97"
#define IC_TOWER "\xEF\x94\x99"
#define IC_BELL "\xEF\x83\xB3"
#define IC_SLIDERS "\xEF\x87\x9E"
#define IC_WIFI "\xEF\x87\xAB"
#define IC_MUSIC "\xEF\x80\x81"
#define IC_SUN "\xEF\x86\x85"
#define IC_MOON "\xEF\x86\x86"
#define IC_PALETTE "\xEF\x94\xBF"
#define IC_PIN "\xEF\x8F\x85"
#define IC_DESKTOP "\xEF\x84\x88"
#define IC_TRASH "\xEF\x8B\xAD"
#define IC_CHECK "\xEF\x80\x8C"
#define IC_STAR "\xEF\x80\x85"
#define IC_PLAY "\xEF\x81\x8B"
#define IC_PAUSE "\xEF\x81\x8C"
#define IC_PREV "\xEF\x81\x88"
#define IC_NEXT "\xEF\x81\x91"
#define IC_PLUS "\xEF\x81\xA7"
#define IC_MINUS "\xEF\x81\xA8"
#define IC_CALENDAR "\xEF\x81\xB3"
#define IC_CHEV_R "\xEF\x81\x94"
#define IC_CHEV_D "\xEF\x81\xB8"
#define IC_CLOSE "\xEF\x80\x8D"
#define IC_SYNC "\xEF\x80\xA1"
#define IC_LOCK "\xEF\x80\xA3"
#define IC_CLOUD "\xEF\x83\x82"

// Farben
#define COL_TEXT 0xEAF5FF
#define COL_TEXT2 0xBFDFFF
#define COL_MUTED 0x8FBDE6
#define COL_ACCENT 0x9AD4FF
#define COL_B1 0x9AD4FF
#define COL_B2 0x4DB0FA
#define COL_B3 0x2490EC
#define COL_EDGE 0x1A6FC2
#define COL_DARK 0x052440
#define COL_GLASS_TXT 0xCFE8FF
#define COL_DIM 0x6F98C0
#define COL_RED 0xFFA79C
#define COL_NIGHT_TXT 0x5280AD
#define C(h) lv_color_hex(h)

// ---------------------------------------------------------------------------
static lv_style_t sScreen, sCard, sBtnBlue, sBtnBluePr, sBtnGlass, sBtnGlassPr, sBtnChipOn, sBtnChipOff, sRow;

static lv_obj_t *scrMain, *scrEdit, *scrRing, *scrNight;
static lv_obj_t* pages[4];
static lv_obj_t* navBtn[4];
static int curPage = 0;
static lv_obj_t* modal = nullptr;  // offenes Dialogfenster
static lv_obj_t* ovUpdate = nullptr;
static lv_obj_t *ovUpdLabel, *ovUpdBar;

// Start
static lv_obj_t* lbRoom;
static lv_obj_t* dlgSensor = nullptr;  // Sensorzustand im WLAN-Fenster
static lv_obj_t *lbDate, *lbRadioInd, *lbWifi, *lbWIcon, *lbWTemp, *lbWDesc, *lbWSub, *lbNA1, *lbNA2, *lbNA3;
// Radio
static lv_obj_t *btnAll, *btnFav, *stList, *lbRStatus, *lbRName, *lbRTitle, *lbPlayIcon, *lbVol, *slVol;
static bool onlyFav = false;
static uint32_t builtStationsRev = 0;
static std::vector<lv_obj_t*> stRows;
static std::vector<int> stRowIdx;
// Wecker
static lv_obj_t *alList, *lbSnooze;
// Einstellungen
static lv_obj_t *lbWifiSub, *lbBright, *slBright, *swatch[6], *swNight, *lbNightRange, *lbNightBright, *slNight, *nightRow,
    *lbOff, *lbCity;
// Wecker bearbeiten
static lv_obj_t *lbEditTitle, *rlHour, *rlMin, *btnOnce, *btnWeek, *onceBox, *lbOnce, *daysRow, *dayBtn[7], *ddTone, *lbEVol,
    *slEVol, *btnDel;
static int editIdx = -1;
static Alarm editA;
// Wecker klingelt
static lv_obj_t *lbRingSub, *lbSnoozeSub, *ringCircle;
// Nacht
static lv_obj_t* lbNTemp;
static lv_obj_t *lbNDate, *lbNAlarm, *lbNRadio;

// Dialog-Zustaende
static lv_obj_t *dlgList = nullptr, *dlgStatus = nullptr, *dlgTa = nullptr, *dlgKb = nullptr;
static int dlgKind = 0;  // 1 WLAN, 2 Passwort, 3 Ort, 4 Nachtzeit, 5 Display aus, 6 Temperatur
static lv_obj_t* offDay[4];
static lv_obj_t* offNight[4];
static const char* OFF_TXT[4] = {"Nie", "1 Min", "5 Min", "15 Min"};
static String dlgSsid;
static int lastScanShown = -1;
static int lastConnShown = -1;
static int lastGeoShown = -1;
static lv_obj_t *rlNFh, *rlNFm, *rlNTh, *rlNTm;

static int lastMinuteShown = -1;
static String lastDateShown;

// ---------------------------------------------------------------------------
// Hilfsfunktionen

static void initStyles() {
  lv_style_init(&sScreen);
  lv_style_set_bg_color(&sScreen, C(0x12315A));
  lv_style_set_bg_grad_color(&sScreen, C(0x050C18));
  lv_style_set_bg_grad_dir(&sScreen, LV_GRAD_DIR_VER);
  lv_style_set_bg_opa(&sScreen, LV_OPA_COVER);
  lv_style_set_text_color(&sScreen, C(COL_TEXT));
  lv_style_set_text_font(&sScreen, &nw_font_14);

  lv_style_init(&sCard);
  lv_style_set_radius(&sCard, 16);
  lv_style_set_bg_color(&sCard, lv_color_white());
  lv_style_set_bg_opa(&sCard, 22);
  lv_style_set_border_color(&sCard, C(COL_ACCENT));
  lv_style_set_border_opa(&sCard, 48);
  lv_style_set_border_width(&sCard, 1);

  lv_style_init(&sBtnBlue);
  lv_style_set_radius(&sBtnBlue, 12);
  lv_style_set_bg_color(&sBtnBlue, C(COL_B1));
  lv_style_set_bg_grad_color(&sBtnBlue, C(COL_B3));
  lv_style_set_bg_grad_dir(&sBtnBlue, LV_GRAD_DIR_VER);
  lv_style_set_bg_opa(&sBtnBlue, LV_OPA_COVER);
  lv_style_set_border_side(&sBtnBlue, LV_BORDER_SIDE_BOTTOM);
  lv_style_set_border_width(&sBtnBlue, 4);
  lv_style_set_border_color(&sBtnBlue, C(COL_EDGE));
  lv_style_set_border_opa(&sBtnBlue, LV_OPA_COVER);
  lv_style_set_text_color(&sBtnBlue, C(COL_DARK));

  lv_style_init(&sBtnBluePr);
  lv_style_set_translate_y(&sBtnBluePr, 3);
  lv_style_set_border_width(&sBtnBluePr, 1);
  lv_style_set_bg_grad_color(&sBtnBluePr, C(0x1F7FDB));

  lv_style_init(&sBtnGlass);
  lv_style_set_radius(&sBtnGlass, 12);
  lv_style_set_bg_color(&sBtnGlass, lv_color_white());
  lv_style_set_bg_opa(&sBtnGlass, 26);
  lv_style_set_border_side(&sBtnGlass, LV_BORDER_SIDE_BOTTOM);
  lv_style_set_border_width(&sBtnGlass, 3);
  lv_style_set_border_color(&sBtnGlass, lv_color_black());
  lv_style_set_border_opa(&sBtnGlass, 140);
  lv_style_set_outline_width(&sBtnGlass, 1);
  lv_style_set_outline_color(&sBtnGlass, C(COL_ACCENT));
  lv_style_set_outline_opa(&sBtnGlass, 46);
  lv_style_set_outline_pad(&sBtnGlass, 0);
  lv_style_set_text_color(&sBtnGlass, C(COL_GLASS_TXT));

  lv_style_init(&sBtnGlassPr);
  lv_style_set_translate_y(&sBtnGlassPr, 2);
  lv_style_set_border_width(&sBtnGlassPr, 1);
  lv_style_set_bg_opa(&sBtnGlassPr, 60);

  lv_style_init(&sBtnChipOn);
  lv_style_set_radius(&sBtnChipOn, 8);
  lv_style_set_bg_color(&sBtnChipOn, C(COL_B1));
  lv_style_set_bg_grad_color(&sBtnChipOn, C(COL_B2));
  lv_style_set_bg_grad_dir(&sBtnChipOn, LV_GRAD_DIR_VER);
  lv_style_set_bg_opa(&sBtnChipOn, LV_OPA_COVER);
  lv_style_set_border_side(&sBtnChipOn, LV_BORDER_SIDE_BOTTOM);
  lv_style_set_border_width(&sBtnChipOn, 2);
  lv_style_set_border_color(&sBtnChipOn, C(COL_EDGE));
  lv_style_set_text_color(&sBtnChipOn, C(COL_DARK));

  lv_style_init(&sBtnChipOff);
  lv_style_set_radius(&sBtnChipOff, 8);
  lv_style_set_bg_color(&sBtnChipOff, lv_color_white());
  lv_style_set_bg_opa(&sBtnChipOff, 14);
  lv_style_set_border_width(&sBtnChipOff, 1);
  lv_style_set_border_color(&sBtnChipOff, C(COL_ACCENT));
  lv_style_set_border_opa(&sBtnChipOff, 70);
  lv_style_set_text_color(&sBtnChipOff, C(0xA9CDEE));

  lv_style_init(&sRow);
  lv_style_set_bg_color(&sRow, C(COL_B2));
  lv_style_set_bg_opa(&sRow, 0);
  lv_style_set_border_side(&sRow, LV_BORDER_SIDE_BOTTOM);
  lv_style_set_border_width(&sRow, 1);
  lv_style_set_border_color(&sRow, C(COL_ACCENT));
  lv_style_set_border_opa(&sRow, 26);
}

static lv_obj_t* box(lv_obj_t* p, int x, int y, int w, int h) {
  lv_obj_t* o = lv_obj_create(p);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  return o;
}

static lv_obj_t* card(lv_obj_t* p, int x, int y, int w, int h) {
  lv_obj_t* o = box(p, x, y, w, h);
  lv_obj_add_style(o, &sCard, 0);
  return o;
}

static lv_obj_t* label(lv_obj_t* p, const lv_font_t* f, uint32_t col, const char* t) {
  lv_obj_t* l = lv_label_create(p);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, C(col), 0);
  lv_label_set_text(l, t);
  return l;
}

// Nur aendern, wenn sich etwas aendert (sonst zeichnet LVGL staendig neu)
static void setText(lv_obj_t* l, const char* t) {
  if (strcmp(lv_label_get_text(l), t) != 0) lv_label_set_text(l, t);
}
static void setTextFmt(lv_obj_t* l, const char* fmt, ...) {
  char b[192];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof(b), fmt, ap);
  va_end(ap);
  setText(l, b);
}
static uint32_t freeInternalKb() {
#ifdef ESP_PLATFORM
  return heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024;
#else
  return 0;
#endif
}

static void setColor(lv_obj_t* o, uint32_t col) {
  lv_color_t c = C(col);
  if (lv_obj_get_style_text_color(o, 0).full != c.full) lv_obj_set_style_text_color(o, c, 0);
}
static void setHidden(lv_obj_t* o, bool h) {
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) == h) return;
  if (h) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
}

// ---- Grosse Uhr ----
// Stunden ohne fuehrende Null (4:23), jede Ziffer auf festem Platz, damit die Uhr
// beim Umspringen nicht wandert, als Ganzes mittig. Der Doppelpunkt besteht aus
// zwei Punkten, nach dem Muster des Nutzers (Ziffern: Google Sans 500).
struct BigClock {
  lv_obj_t* box = nullptr;
  lv_obj_t* dig[4] = {};
  lv_obj_t* dot[2] = {};
  int dw = 0, cw = 0, dotD = 0, dotY0 = 0, dotY1 = 0;
  int lastH = -2, lastM = -2;
  uint32_t color = 0;
};

static void bigClockColor(BigClock& c, uint32_t col) {
  if (col == c.color) return;
  c.color = col;
  for (int i = 0; i < 4; i++) lv_obj_set_style_text_color(c.dig[i], C(col), 0);
  for (int i = 0; i < 2; i++) lv_obj_set_style_bg_color(c.dot[i], C(col), 0);
}

static void bigClockSet(BigClock& c, int h, int m) {  // h < 0: keine Uhrzeit
  if (h == c.lastH && m == c.lastM) return;
  c.lastH = h;
  c.lastM = m;
  char hs[3], ms[3];
  if (h < 0) {
    strcpy(hs, "--");
    strcpy(ms, "--");
  } else {
    snprintf(hs, sizeof(hs), "%d", h);
    snprintf(ms, sizeof(ms), "%02d", m);
  }
  int nh = strlen(hs);
  int x = 0;
  for (int i = 0; i < 2; i++) {
    bool used = i < nh;
    setHidden(c.dig[i], !used);
    if (!used) continue;
    char t[2] = {hs[i], 0};
    setText(c.dig[i], t);
    lv_obj_set_x(c.dig[i], x);
    x += c.dw;
  }
  int dx = x + (c.cw - c.dotD) / 2;
  lv_obj_set_pos(c.dot[0], dx, c.dotY0);
  lv_obj_set_pos(c.dot[1], dx, c.dotY1);
  x += c.cw;
  for (int i = 0; i < 2; i++) {
    char t[2] = {ms[i], 0};
    setText(c.dig[2 + i], t);
    lv_obj_set_x(c.dig[2 + i], x);
    x += c.dw;
  }
  lv_obj_set_width(c.box, x);
}

static void bigClockCreate(BigClock& c, lv_obj_t* parent, const lv_font_t* font, int dw, uint32_t col) {
  c.box = lv_obj_create(parent);
  lv_obj_remove_style_all(c.box);
  lv_obj_clear_flag(c.box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(c.box, LV_OBJ_FLAG_SCROLLABLE);
  int lh = lv_font_get_line_height(font);
  lv_obj_set_height(c.box, lh);
  lv_font_glyph_dsc_t g;
  lv_font_get_glyph_dsc(font, &g, '7', 0);
  int base = lh - font->base_line;  // Grundlinie im Label
  int cap = g.box_h + g.ofs_y;      // Ziffernhoehe ueber der Grundlinie
  // Ziffernabstand wie im Muster: 83 % der Ziffernhoehe pro Ziffer
  c.dw = dw > 0 ? dw : cap * 83 / 100;
  for (int i = 0; i < 4; i++) {
    c.dig[i] = label(c.box, font, col, "-");
    lv_obj_set_width(c.dig[i], c.dw);
    lv_obj_set_style_text_align(c.dig[i], LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_y(c.dig[i], 0);
  }
  // Doppelpunkt nach Muster: Punkte 20 % der Ziffernhoehe, der untere sitzt auf
  // der Grundlinie, der obere mittig bei 63 % der Ziffernhoehe.
  c.dotD = cap * 20 / 100;
  if (c.dotD < 4) c.dotD = 4;
  c.dotY1 = base - c.dotD;
  c.dotY0 = base - cap * 63 / 100 - c.dotD / 2;
  c.cw = c.dotD + 2 * (cap * 10 / 100);
  for (int i = 0; i < 2; i++) {
    lv_obj_t* d = lv_obj_create(c.box);
    lv_obj_remove_style_all(d);
    lv_obj_clear_flag(d, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(d, c.dotD, c.dotD);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(d, C(col), 0);
    c.dot[i] = d;
  }
  c.color = col;
  bigClockSet(c, -1, 0);
}

static BigClock clkStart, clkNight, clkNightBig, clkRing;
static void setBgOpa(lv_obj_t* o, lv_opa_t v) {
  if (lv_obj_get_style_bg_opa(o, 0) != v) lv_obj_set_style_bg_opa(o, v, 0);
}

static void styleBtn(lv_obj_t* b, int kind) {  // 0 Glas, 1 Blau, 2 Chip aus, 3 Chip an
  lv_obj_remove_style(b, &sBtnBlue, 0);
  lv_obj_remove_style(b, &sBtnGlass, 0);
  lv_obj_remove_style(b, &sBtnChipOn, 0);
  lv_obj_remove_style(b, &sBtnChipOff, 0);
  lv_obj_remove_style(b, &sBtnBluePr, LV_STATE_PRESSED);
  lv_obj_remove_style(b, &sBtnGlassPr, LV_STATE_PRESSED);
  switch (kind) {
    case 1:
      lv_obj_add_style(b, &sBtnBlue, 0);
      lv_obj_add_style(b, &sBtnBluePr, LV_STATE_PRESSED);
      break;
    case 2:
      lv_obj_add_style(b, &sBtnChipOff, 0);
      lv_obj_add_style(b, &sBtnGlassPr, LV_STATE_PRESSED);
      break;
    case 3:
      lv_obj_add_style(b, &sBtnChipOn, 0);
      lv_obj_add_style(b, &sBtnBluePr, LV_STATE_PRESSED);
      break;
    default:
      lv_obj_add_style(b, &sBtnGlass, 0);
      lv_obj_add_style(b, &sBtnGlassPr, LV_STATE_PRESSED);
  }
}

static lv_obj_t* button(lv_obj_t* p, int x, int y, int w, int h, int kind, const char* txt, const lv_font_t* f,
                        lv_event_cb_t cb, void* ud = nullptr) {
  lv_obj_t* b = lv_btn_create(p);
  lv_obj_remove_style_all(b);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  styleBtn(b, kind);
  lv_obj_set_ext_click_area(b, 4);
  if (txt) {
    lv_obj_t* l = lv_label_create(b);
    lv_obj_set_style_text_font(l, f, 0);
    lv_label_set_text(l, txt);
    lv_obj_center(l);
  }
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  return b;
}

static lv_obj_t* btnLabel(lv_obj_t* b) { return lv_obj_get_child(b, 0); }

static lv_obj_t* slider(lv_obj_t* p, int x, int y, int w, bool big, int mn, int mx, int val, lv_event_cb_t cb) {
  lv_obj_t* s = lv_slider_create(p);
  lv_obj_remove_style_all(s);
  lv_obj_set_pos(s, x, y);
  lv_obj_set_size(s, w, big ? 14 : 8);
  lv_slider_set_range(s, mn, mx);
  lv_slider_set_value(s, val, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(s, lv_color_black(), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(s, 115, LV_PART_MAIN);
  lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, LV_PART_MAIN);
  lv_obj_set_style_bg_color(s, C(COL_B3), LV_PART_INDICATOR);
  lv_obj_set_style_bg_grad_color(s, C(COL_B1), LV_PART_INDICATOR);
  lv_obj_set_style_bg_grad_dir(s, LV_GRAD_DIR_HOR, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(s, lv_color_white(), LV_PART_KNOB);
  lv_obj_set_style_bg_grad_color(s, C(0xCFE8FF), LV_PART_KNOB);
  lv_obj_set_style_bg_grad_dir(s, LV_GRAD_DIR_VER, LV_PART_KNOB);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_set_style_pad_all(s, big ? 8 : 5, LV_PART_KNOB);
  lv_obj_set_style_border_side(s, LV_BORDER_SIDE_BOTTOM, LV_PART_KNOB);
  lv_obj_set_style_border_width(s, big ? 3 : 2, LV_PART_KNOB);
  lv_obj_set_style_border_color(s, C(COL_EDGE), LV_PART_KNOB);
  lv_obj_set_ext_click_area(s, big ? 16 : 12);
  if (cb) lv_obj_add_event_cb(s, cb, LV_EVENT_VALUE_CHANGED, nullptr);
  return s;
}

static lv_obj_t* toggle(lv_obj_t* p, int x, int y, int w, int h, bool on, lv_event_cb_t cb, void* ud) {
  lv_obj_t* sw = lv_switch_create(p);
  lv_obj_set_pos(sw, x, y);
  lv_obj_set_size(sw, w, h);
  lv_obj_set_style_bg_color(sw, lv_color_black(), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(sw, 115, LV_PART_MAIN);
  lv_obj_set_style_border_width(sw, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(sw, C(COL_ACCENT), LV_PART_MAIN);
  lv_obj_set_style_border_opa(sw, 64, LV_PART_MAIN);
  lv_obj_set_style_bg_color(sw, C(COL_B2), LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_grad_color(sw, C(COL_B3), LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_grad_dir(sw, LV_GRAD_DIR_VER, LV_PART_INDICATOR | LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(sw, lv_color_white(), LV_PART_KNOB);
  lv_obj_set_style_pad_all(sw, -3, LV_PART_KNOB);
  lv_obj_set_ext_click_area(sw, 8);
  if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
  if (cb) lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, ud);
  return sw;
}

// Zeilenabstand so setzen, dass die grosse Schrift der Auswahl genau
// mit den kleinen Zeilen mitlaeuft (gleicher Zeilenabstand in beiden Teilen)
static void setRollerSpacing(lv_obj_t* r, int mainSpace) {
  const lv_font_t* fm = lv_obj_get_style_text_font(r, LV_PART_MAIN);
  const lv_font_t* fs = lv_obj_get_style_text_font(r, LV_PART_SELECTED);
  int pitch = fm->line_height + mainSpace;
  int selSpace = pitch - fs->line_height;
  if (selSpace < 0) selSpace = 0;
  lv_obj_set_style_text_line_space(r, mainSpace, LV_PART_MAIN);
  lv_obj_set_style_text_line_space(r, selSpace, LV_PART_SELECTED);
}

static void styleRoller(lv_obj_t* r, const lv_font_t* sel) {
  lv_obj_set_style_bg_opa(r, 0, LV_PART_MAIN);
  lv_obj_set_style_border_width(r, 0, LV_PART_MAIN);
  lv_obj_set_style_text_font(r, &nw_font_20, LV_PART_MAIN);
  lv_obj_set_style_text_color(r, C(COL_DIM), LV_PART_MAIN);
  lv_obj_set_style_text_line_space(r, 26, LV_PART_MAIN);
  lv_obj_set_style_text_align(r, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  lv_obj_set_style_pad_all(r, 0, LV_PART_MAIN);
  lv_obj_set_style_bg_color(r, C(COL_B2), LV_PART_SELECTED);
  lv_obj_set_style_bg_opa(r, 46, LV_PART_SELECTED);
  lv_obj_set_style_border_width(r, 1, LV_PART_SELECTED);
  lv_obj_set_style_border_color(r, C(COL_ACCENT), LV_PART_SELECTED);
  lv_obj_set_style_border_opa(r, 97, LV_PART_SELECTED);
  lv_obj_set_style_radius(r, 12, LV_PART_SELECTED);
  lv_obj_set_style_text_font(r, sel, LV_PART_SELECTED);
  lv_obj_set_style_text_color(r, C(COL_TEXT), LV_PART_SELECTED);
  setRollerSpacing(r, 26);
}

static String two(int v) {
  char b[4];
  snprintf(b, sizeof(b), "%02d", v);
  return String(b);
}

static String hhmm(int h, int m) { return two(h) + ":" + two(m); }

static String rollerOpts(int count, int step) {
  String s;
  for (int i = 0; i < count; i += step) {
    if (s.length()) s += "\n";
    s += two(i);
  }
  return s;
}

static String dateShort(int32_t day) {
  // Tag -> "Fr, 18. Dez."
  time_t t = (time_t)day * 86400 + 12 * 3600;
  struct tm g;
  gmtime_r(&t, &g);
  return String(WEEKDAY_SHORT[g.tm_wday]) + ", " + g.tm_mday + ". " + MONTH_SHORT[g.tm_mon];
}

static String stationName(int idx) {
  if (idx < 0 || idx >= (int)cfg.stations.size()) return "Signalton";
  return cfg.stations[idx].name;
}

// ---------------------------------------------------------------------------
// Navigation

static void setPage(int p);
static void rebuildStations();
static void rebuildAlarms();
static void refreshSettings();
static void openEdit(int idx);
static void openWifiDialog(bool scan = true);
static void openCityDialog();
static void openNightDialog();
static void closeModal();

static void onNav(lv_event_t* e) { setPage((int)(intptr_t)lv_event_get_user_data(e)); }

static void setPage(int p) {
  curPage = p;
  for (int i = 0; i < 4; i++) {
    if (i == p) lv_obj_clear_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
    styleBtn(navBtn[i], i == p ? 1 : 0);
  }
  if (p == 1) rebuildStations();
  if (p == 2) rebuildAlarms();
  if (p == 3) refreshSettings();
  if (lv_scr_act() != scrMain) lv_scr_load(scrMain);
}

static void buildNav(lv_obj_t* scr) {
  lv_obj_t* bar = box(scr, 0, 256, 480, 64);
  lv_obj_set_style_bg_color(bar, C(0x030913), 0);
  lv_obj_set_style_bg_opa(bar, 200, 0);
  lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_TOP, 0);
  lv_obj_set_style_border_width(bar, 1, 0);
  lv_obj_set_style_border_color(bar, C(COL_ACCENT), 0);
  lv_obj_set_style_border_opa(bar, 36, 0);
  const char* icons[4] = {IC_CLOCK, IC_TOWER, IC_BELL, IC_SLIDERS};
  const char* names[4] = {"Start", "Radio", "Wecker", "Einstellungen"};
  for (int i = 0; i < 4; i++) {
    lv_obj_t* b = button(bar, 12 + i * 116, 6, 108, 46, i == 0 ? 1 : 0, nullptr, nullptr, onNav, (void*)(intptr_t)i);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(b, 2, 0);
    lv_obj_t* ic = lv_label_create(b);
    lv_obj_set_style_text_font(ic, &nw_icon_18, 0);
    lv_label_set_text(ic, icons[i]);
    lv_obj_t* tx = lv_label_create(b);
    lv_obj_set_style_text_font(tx, &nw_font_12, 0);
    lv_label_set_text(tx, names[i]);
    navBtn[i] = b;
  }
}

// ---------------------------------------------------------------------------
// Start

static void onAlarmCard(lv_event_t*) { setPage(2); }

static void openTempDialog();
static void onRoomTap(lv_event_t*) { openTempDialog(); }

static void updateRoom() {
  static int nightLayout = -1;  // 0 Datum mittig, 1 Datum links + Temperatur rechts
  int lay = climateOk() ? 1 : 0;
  if (lay != nightLayout) {
    nightLayout = lay;
    if (lay) lv_obj_align(lbNDate, LV_ALIGN_TOP_LEFT, 14, 12);
    else lv_obj_align(lbNDate, LV_ALIGN_TOP_MID, 0, 12);
    setHidden(lbNTemp, !lay);
  }
  if (!climateOk()) {
    setHidden(lbRoom, true);
    return;
  }
  char nt[16];
  snprintf(nt, sizeof(nt), "%.1f °C", climateTemp());
  for (char* p = nt; *p; p++)
    if (*p == '.') *p = ',';
  setText(lbNTemp, nt);
  char b[64];
  snprintf(b, sizeof(b), "Innen %.1f °C · Luftfeuchte %d %%", climateTemp(), (int)lroundf(climateHum()));
  for (char* p = b; *p; p++)
    if (*p == '.') *p = ',';  // deutsches Komma
  setText(lbRoom, b);
  setHidden(lbRoom, false);
}

static void buildStart(lv_obj_t* pg) {
  lbDate = label(pg, &nw_font_14, COL_TEXT2, "");
  lv_obj_set_pos(lbDate, 14, 11);
  lbWifi = label(pg, &nw_font_14, COL_ACCENT, IC_WIFI);
  lv_obj_align(lbWifi, LV_ALIGN_TOP_RIGHT, -14, 10);
  lbRadioInd = label(pg, &nw_font_12, COL_ACCENT, "");
  lv_obj_align(lbRadioInd, LV_ALIGN_TOP_RIGHT, -40, 12);
  lv_label_set_long_mode(lbRadioInd, LV_LABEL_LONG_DOT);
  lv_obj_set_style_max_width(lbRadioInd, 200, 0);

  bigClockCreate(clkStart, pg, &nw_gclock_118, 0, CLOCK_COLORS[0]);
  lv_obj_align(clkStart.box, LV_ALIGN_TOP_MID, 0, 37);

  // Raumklima (nur sichtbar, wenn der Sensor angeschlossen ist)
  lbRoom = label(pg, &nw_font_14, COL_TEXT2, "");
  lv_obj_align(lbRoom, LV_ALIGN_TOP_MID, 0, 132);
  lv_obj_add_flag(lbRoom, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(lbRoom, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(lbRoom, 12);
  lv_obj_add_event_cb(lbRoom, onRoomTap, LV_EVENT_CLICKED, nullptr);

  // Wetter
  lv_obj_t* w = card(pg, 14, 160, 221, 74);
  lbWIcon = label(w, &nw_icon_40, COL_ACCENT, IC_CLOUD);
  lv_obj_align(lbWIcon, LV_ALIGN_LEFT_MID, 12, 0);
  lbWTemp = label(w, &nw_font_28, COL_TEXT, "–");
  lv_obj_set_pos(lbWTemp, 66, 8);
  lbWDesc = label(w, &nw_font_12, COL_TEXT2, "");
  lv_obj_align_to(lbWDesc, lbWTemp, LV_ALIGN_OUT_RIGHT_BOTTOM, 8, -6);
  lbWSub = label(w, &nw_font_12, COL_MUTED, "");
  lv_obj_set_pos(lbWSub, 66, 46);
  lv_obj_set_width(lbWSub, 146);
  lv_label_set_long_mode(lbWSub, LV_LABEL_LONG_DOT);

  // Naechster Wecker
  lv_obj_t* a = card(pg, 245, 160, 221, 74);
  lv_obj_add_flag(a, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(a, onAlarmCard, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* circ = box(a, 12, 16, 40, 40);
  lv_obj_set_style_radius(circ, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(circ, C(COL_B1), 0);
  lv_obj_set_style_bg_grad_color(circ, C(COL_B3), 0);
  lv_obj_set_style_bg_grad_dir(circ, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(circ, LV_OPA_COVER, 0);
  lv_obj_set_style_border_side(circ, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_border_width(circ, 3, 0);
  lv_obj_set_style_border_color(circ, C(COL_EDGE), 0);
  lv_obj_clear_flag(circ, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* bell = label(circ, &nw_icon_18, COL_DARK, IC_BELL);
  lv_obj_center(bell);
  lbNA1 = label(a, &nw_font_12, COL_MUTED, "Nächster Wecker");
  lv_obj_set_pos(lbNA1, 62, 9);
  lbNA2 = label(a, &nw_font_20, COL_TEXT, "");
  lv_obj_set_pos(lbNA2, 62, 25);
  lbNA3 = label(a, &nw_font_12, COL_TEXT2, "");
  lv_obj_set_pos(lbNA3, 62, 50);
  lv_obj_set_width(lbNA3, 152);
  lv_label_set_long_mode(lbNA3, LV_LABEL_LONG_DOT);
}

static void updateClockColor() {
  bigClockColor(clkStart, CLOCK_COLORS[cfg.s.clockColor]);
}

// ---------------------------------------------------------------------------
// Radio

static void rebuildStationsCb(void*) { rebuildStations(); }
static void rebuildAlarmsCb(void*) { rebuildAlarms(); }
static void rebuildStationsLater() { lv_async_call(rebuildStationsCb, nullptr); }
static void rebuildAlarmsLater() { lv_async_call(rebuildAlarmsCb, nullptr); }

static void onStationRow(lv_event_t* e) {
  int idx = (int)(intptr_t)lv_event_get_user_data(e);
  cfg.s.lastStation = idx;
  configSave();
  radioSetVolume(cfg.s.volume);
  radioPlayStation(idx);
  rebuildStationsLater();
}

static void onStar(lv_event_t* e) {
  int idx = (int)(intptr_t)lv_event_get_user_data(e);
  if (idx < 0 || idx >= (int)cfg.stations.size()) return;
  cfg.stations[idx].fav = !cfg.stations[idx].fav;
  configSave();
  rebuildStationsLater();
}

static void onFilter(lv_event_t* e) {
  onlyFav = (bool)(intptr_t)lv_event_get_user_data(e);
  rebuildStationsLater();
}

static void onPlay(lv_event_t*) {
  if (radioIsActive()) radioStop();
  else {
    radioSetVolume(cfg.s.volume);
    radioPlayStation(cfg.s.lastStation);
  }
}

static void onPrevNext(lv_event_t* e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e);
  int n = cfg.stations.size();
  if (n == 0) return;
  cfg.s.lastStation = (cfg.s.lastStation + d + n) % n;
  configSave();
  radioSetVolume(cfg.s.volume);
  radioPlayStation(cfg.s.lastStation);
  rebuildStationsLater();
}

static void onVolume(lv_event_t* e) {
  int v = lv_slider_get_value(lv_event_get_target(e));
  cfg.s.volume = v;
  if (!alarmRinging()) radioSetVolume(v);
  lv_label_set_text_fmt(lbVol, "%d %%", v);
  configSave();
}

static void rebuildStations() {
  builtStationsRev = stationsRev;
  lv_obj_clean(stList);
  stRows.clear();
  stRowIdx.clear();
  styleBtn(btnAll, onlyFav ? 0 : 1);
  styleBtn(btnFav, onlyFav ? 1 : 0);
  RadioStatus rs = radioStatus();
  int cur = rs.active ? rs.station : -1;
  int shown = 0;
  for (int i = 0; i < (int)cfg.stations.size(); i++) {
    const Station& s = cfg.stations[i];
    if (onlyFav && !s.fav) continue;
    lv_obj_t* row = lv_obj_create(stList);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), 44);
    lv_obj_add_style(row, &sRow, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    if (i == cur) lv_obj_set_style_bg_opa(row, 90, 0);
    lv_obj_set_style_bg_opa(row, 50, LV_STATE_PRESSED);
    lv_obj_add_event_cb(row, onStationRow, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    lv_obj_t* l = label(row, &nw_font_16, COL_TEXT, s.name.c_str());
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, 0);
    lv_obj_set_width(l, 190);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_t* star = lv_btn_create(row);
    lv_obj_remove_style_all(star);
    lv_obj_set_size(star, 44, 44);
    lv_obj_align(star, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(star, onStar, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    lv_obj_t* sl = label(star, &nw_icon_18, s.fav ? COL_B2 : 0x3F6286, IC_STAR);
    lv_obj_center(sl);
    stRows.push_back(row);
    stRowIdx.push_back(i);
    shown++;
  }
  if (shown == 0) {
    lv_obj_t* l = label(stList, &nw_font_14, COL_MUTED, onlyFav ? "Noch keine Favoriten.\nTippe auf den Stern." : "Keine Sender");
    lv_obj_set_style_pad_all(l, 14, 0);
  }
}

static void buildRadio(lv_obj_t* pg) {
  btnAll = button(pg, 12, 10, 127, 32, 1, "Alle Sender", &nw_font_12, onFilter, (void*)0);
  btnFav = button(pg, 147, 10, 127, 32, 0, IC_STAR " Favoriten", &nw_font_12, onFilter, (void*)1);
  stList = card(pg, 12, 50, 262, 198);
  lv_obj_add_flag(stList, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(stList, LV_DIR_VER);
  lv_obj_set_flex_flow(stList, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_clip_corner(stList, true, 0);
  lv_obj_set_style_width(stList, 3, LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_color(stList, C(COL_ACCENT), LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_opa(stList, 90, LV_PART_SCROLLBAR);

  lv_obj_t* r = card(pg, 284, 10, 184, 238);
  lbRStatus = label(r, &nw_font_12, COL_MUTED, "GESTOPPT");
  lv_obj_set_style_text_letter_space(lbRStatus, 1, 0);
  lv_obj_set_pos(lbRStatus, 12, 12);
  lbRName = label(r, &nw_font_16, COL_TEXT, "");
  lv_obj_set_pos(lbRName, 12, 30);
  lv_obj_set_width(lbRName, 160);
  lv_label_set_long_mode(lbRName, LV_LABEL_LONG_WRAP);
  lbRTitle = label(r, &nw_font_12, COL_TEXT2, "");
  lv_obj_set_pos(lbRTitle, 12, 72);
  lv_obj_set_size(lbRTitle, 160, 32);
  lv_label_set_long_mode(lbRTitle, LV_LABEL_LONG_DOT);

  lv_obj_t* prev = button(r, 13, 121, 40, 40, 0, IC_PREV, &nw_icon_18, onPrevNext, (void*)-1);
  lv_obj_set_style_radius(prev, LV_RADIUS_CIRCLE, 0);
  lv_obj_t* play = button(r, 62, 110, 58, 58, 1, nullptr, nullptr, onPlay);
  lv_obj_set_style_radius(play, LV_RADIUS_CIRCLE, 0);
  lbPlayIcon = label(play, &nw_icon_24, COL_DARK, IC_PLAY);
  lv_obj_center(lbPlayIcon);
  lv_obj_t* next = button(r, 129, 121, 40, 40, 0, IC_NEXT, &nw_icon_18, onPrevNext, (void*)1);
  lv_obj_set_style_radius(next, LV_RADIUS_CIRCLE, 0);

  lv_obj_t* lv = label(r, &nw_font_12, COL_MUTED, "Lautstärke");
  lv_obj_set_pos(lv, 12, 180);
  lbVol = label(r, &nw_font_12, COL_TEXT, "");
  lv_obj_align(lbVol, LV_ALIGN_TOP_RIGHT, -12, 180);
  lv_label_set_text_fmt(lbVol, "%d %%", cfg.s.volume);
  slVol = slider(r, 22, 208, 140, true, 0, 100, cfg.s.volume, onVolume);
}

static void updateRadioPage(const RadioStatus& rs) {
  const char* stat = "GESTOPPT";
  if (rs.active) {
    if (rs.connecting) stat = "VERBINDE …";
    else if (rs.error.length()) stat = "STÖRUNG";
    else if (rs.playing) stat = "LÄUFT GERADE";
    else stat = "VERBINDE …";
  }
  setText(lbRStatus, stat);
  String name = rs.active ? rs.name : stationName(cfg.s.lastStation);
  if (strcmp(lv_label_get_text(lbRName), name.c_str())) setText(lbRName, name.c_str());
  String sub = rs.active ? (rs.error.length() ? rs.error : rs.title) : String("Zum Abspielen ") + IC_PLAY + " antippen";
  if (strcmp(lv_label_get_text(lbRTitle), sub.c_str())) setText(lbRTitle, sub.c_str());
  setText(lbPlayIcon, rs.active ? IC_PAUSE : IC_PLAY);
  // Markierung des laufenden Senders
  int cur = rs.active ? rs.station : -1;
  for (size_t i = 0; i < stRows.size(); i++)
    setBgOpa(stRows[i], stRowIdx[i] == cur ? 90 : 0);
}

// ---------------------------------------------------------------------------
// Wecker

static void onAlarmToggle(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i < 0 || i >= (int)cfg.alarms.size()) return;
  bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
  Alarm& a = cfg.alarms[i];
  a.enabled = on;
  if (on && a.once) a.onceDay = alarmOnceDayFor(a.hour, a.minute);
  configSave();
  rebuildAlarmsLater();
}

static void onAlarmCardEdit(lv_event_t* e) { openEdit((int)(intptr_t)lv_event_get_user_data(e)); }
static void onNewAlarm(lv_event_t*) { openEdit(-1); }

static void onSnoozeStep(lv_event_t* e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e);
  int v = cfg.s.snooze + d;
  if (v < 1) v = 1;
  if (v > 30) v = 30;
  cfg.s.snooze = v;
  configSave();
  lv_label_set_text_fmt(lbSnooze, "%d Min.", v);
}

static void rebuildAlarms() {
  lv_obj_clean(alList);
  static const char* dn[7] = {"Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"};
  for (int i = 0; i < (int)cfg.alarms.size(); i++) {
    const Alarm& a = cfg.alarms[i];
    lv_obj_t* c = lv_obj_create(alList);
    lv_obj_remove_style_all(c);
    lv_obj_add_style(c, &sCard, 0);
    lv_obj_set_size(c, 448, 62);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(c, 44, LV_STATE_PRESSED);
    if (!a.enabled) lv_obj_set_style_opa(c, 184, 0);
    lv_obj_add_event_cb(c, onAlarmCardEdit, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    lv_obj_t* t = label(c, &nw_font_28, COL_TEXT, hhmm(a.hour, a.minute).c_str());
    lv_obj_align(t, LV_ALIGN_LEFT_MID, 14, 0);
    if (a.once) {
      lv_obj_t* chip = box(c, 120, 9, 64, 20);
      lv_obj_add_style(chip, &sBtnChipOn, 0);
      lv_obj_clear_flag(chip, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_t* cl = label(chip, &nw_font_12, COL_DARK, "Einmalig");
      lv_obj_center(cl);
      lv_obj_t* dl = label(c, &nw_font_12, COL_TEXT, (dateShort(a.onceDay) + " · danach aus").c_str());
      lv_obj_set_pos(dl, 192, 11);
    } else {
      for (int d = 0; d < 7; d++) {
        bool on = a.days & (1 << d);
        lv_obj_t* chip = box(c, 120 + d * 27, 9, 24, 20);
        lv_obj_add_style(chip, on ? &sBtnChipOn : &sBtnChipOff, 0);
        lv_obj_set_style_radius(chip, 6, 0);
        lv_obj_clear_flag(chip, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t* cl = label(chip, &nw_font_12, on ? COL_DARK : 0xA9CDEE, dn[d]);
        lv_obj_center(cl);
      }
    }
    String tone = a.station < 0 || a.station >= (int)cfg.stations.size() ? String("Signalton")
                                                                         : String("Radio · ") + cfg.stations[a.station].name;
    lv_obj_t* tl = label(c, &nw_font_12, COL_TEXT2, tone.c_str());
    lv_obj_set_pos(tl, 120, 35);
    lv_obj_set_width(tl, 250);
    lv_label_set_long_mode(tl, LV_LABEL_LONG_DOT);
    toggle(c, 382, 16, 52, 28, a.enabled, onAlarmToggle, (void*)(intptr_t)i);
  }
  if (cfg.alarms.empty()) {
    lv_obj_t* l = label(alList, &nw_font_14, COL_MUTED, "Noch kein Wecker – tippe auf „Neuer Wecker“.");
    lv_obj_set_style_pad_all(l, 10, 0);
  }
}

static void buildAlarmsPage(lv_obj_t* pg) {
  lv_obj_t* t = label(pg, &nw_font_20, COL_TEXT, "Wecker");
  lv_obj_set_pos(t, 12, 15);
  button(pg, 330, 10, 138, 32, 1, IC_PLUS " Neuer Wecker", &nw_font_12, onNewAlarm);
  alList = box(pg, 12, 52, 456, 132);
  lv_obj_add_flag(alList, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(alList, LV_DIR_VER);
  lv_obj_set_flex_flow(alList, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(alList, 8, 0);
  lv_obj_set_style_width(alList, 3, LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_color(alList, C(COL_ACCENT), LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_opa(alList, 90, LV_PART_SCROLLBAR);

  lv_obj_t* s = card(pg, 12, 192, 456, 48);
  lv_obj_t* zz = label(s, &nw_font_16, COL_ACCENT, "Zz");
  lv_obj_align(zz, LV_ALIGN_LEFT_MID, 14, 0);
  lv_obj_t* t1 = label(s, &nw_font_16, COL_TEXT, "Schlummern");
  lv_obj_set_pos(t1, 46, 5);
  lv_obj_t* t2 = label(s, &nw_font_12, COL_MUTED, "gilt für alle Wecker");
  lv_obj_set_pos(t2, 46, 26);
  button(s, 306, 6, 36, 34, 0, IC_MINUS, &nw_icon_18, onSnoozeStep, (void*)-1);
  lbSnooze = label(s, &nw_font_16, COL_TEXT, "");
  lv_obj_set_width(lbSnooze, 66);
  lv_obj_set_style_text_align(lbSnooze, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(lbSnooze, 344, 14);
  lv_label_set_text_fmt(lbSnooze, "%d Min.", cfg.s.snooze);
  button(s, 412, 6, 36, 34, 0, IC_PLUS, &nw_icon_18, onSnoozeStep, (void*)1);
}

// ---------------------------------------------------------------------------
// Einstellungen

static void onWifiCard(lv_event_t*) { openWifiDialog(); }
static void onCityCard(lv_event_t*) { openCityDialog(); }
static void onNightRange(lv_event_t*) { openNightDialog(); }

static void onBright(lv_event_t* e) {
  cfg.s.brightness = lv_slider_get_value(lv_event_get_target(e));
  lv_label_set_text_fmt(lbBright, "%d %%", cfg.s.brightness);
  configSave();
}

static void onBrightStep(lv_event_t* e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e);
  int v = cfg.s.brightness + d;
  v = v < 5 ? 5 : (v > 100 ? 100 : v);
  cfg.s.brightness = v;
  lv_slider_set_value(slBright, v, LV_ANIM_OFF);
  lv_label_set_text_fmt(lbBright, "%d %%", v);
  configSave();
}

static void onNightBright(lv_event_t* e) {
  cfg.s.nightBrightness = lv_slider_get_value(lv_event_get_target(e));
  lv_label_set_text_fmt(lbNightBright, "Helligkeit %d %%", cfg.s.nightBrightness);
  configSave();
}

static void onNightStep(lv_event_t* e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e);
  int v = cfg.s.nightBrightness + d;
  v = v < 1 ? 1 : (v > 100 ? 100 : v);
  cfg.s.nightBrightness = v;
  lv_slider_set_value(slNight, v, LV_ANIM_OFF);
  lv_label_set_text_fmt(lbNightBright, "Helligkeit %d %%", v);
  configSave();
}

static void onNightSwitch(lv_event_t* e) {
  cfg.s.nightEnabled = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
  lv_obj_set_style_opa(nightRow, cfg.s.nightEnabled ? LV_OPA_COVER : 115, 0);
  configSave();
}

static void onSwatch(lv_event_t* e) {
  cfg.s.clockColor = (int)(intptr_t)lv_event_get_user_data(e);
  configSave();
  updateClockColor();
  refreshSettings();
}

static void refreshOffDialog() {
  for (int i = 0; i < 4; i++) {
    styleBtn(offDay[i], i == cfg.s.displayOff ? 3 : 2);
    styleBtn(offNight[i], i == cfg.s.displayOffNight ? 3 : 2);
  }
}

static void onOffChip(lv_event_t* e) {
  int v = (int)(intptr_t)lv_event_get_user_data(e);
  if (v >= 10) cfg.s.displayOffNight = v - 10;
  else cfg.s.displayOff = v;
  configSave();
  refreshOffDialog();
  refreshSettings();
}

static void openOffDialog();
static void onOffCard(lv_event_t*) { openOffDialog(); }

static lv_obj_t* settingsHeader(lv_obj_t* c, const char* icon, const char* title) {
  lv_obj_t* ic = label(c, &nw_icon_18, COL_ACCENT, icon);
  lv_obj_set_pos(ic, 12, 9);
  lv_obj_t* t = label(c, &nw_font_14, COL_TEXT, title);
  lv_obj_set_pos(t, 38, 10);
  return t;
}

static void buildSettings(lv_obj_t* pg) {
  const int X1 = 12, X2 = 244, W = 224;
  // WLAN
  lv_obj_t* c1 = card(pg, X1, 10, W, 64);
  lv_obj_add_flag(c1, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(c1, 44, LV_STATE_PRESSED);
  lv_obj_add_event_cb(c1, onWifiCard, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* wi = label(c1, &nw_icon_24, COL_ACCENT, IC_WIFI);
  lv_obj_align(wi, LV_ALIGN_LEFT_MID, 12, 0);
  lv_obj_t* wt = label(c1, &nw_font_14, COL_TEXT, "WLAN");
  lv_obj_set_pos(wt, 48, 13);
  lbWifiSub = label(c1, &nw_font_12, COL_MUTED, "");
  lv_obj_set_pos(lbWifiSub, 48, 34);
  lv_obj_set_width(lbWifiSub, 146);
  lv_label_set_long_mode(lbWifiSub, LV_LABEL_LONG_DOT);
  lv_obj_t* ch1 = label(c1, &nw_icon_18, COL_MUTED, IC_CHEV_R);
  lv_obj_align(ch1, LV_ALIGN_RIGHT_MID, -10, 0);

  // Helligkeit
  lv_obj_t* c2 = card(pg, X2, 10, W, 64);
  settingsHeader(c2, IC_SUN, "Helligkeit");
  lbBright = label(c2, &nw_font_14, COL_ACCENT, "");
  lv_obj_align(lbBright, LV_ALIGN_TOP_RIGHT, -12, 10);
  lv_label_set_text_fmt(lbBright, "%d %%", cfg.s.brightness);
  button(c2, 12, 34, 28, 24, 0, IC_MINUS, &nw_font_12, onBrightStep, (void*)-5);
  slBright = slider(c2, 52, 42, 120, false, 5, 100, cfg.s.brightness, onBright);
  button(c2, 184, 34, 28, 24, 0, IC_PLUS, &nw_font_12, onBrightStep, (void*)5);

  // Uhrfarbe
  lv_obj_t* c3 = card(pg, X1, 82, W, 90);
  settingsHeader(c3, IC_PALETTE, "Uhrfarbe");
  for (int i = 0; i < 6; i++) {
    lv_obj_t* s = lv_btn_create(c3);
    lv_obj_remove_style_all(s);
    lv_obj_set_size(s, 28, 28);
    lv_obj_set_pos(s, 12 + i * 34, 44);
    lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(s, C(CLOCK_COLORS[i]), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s, 2, 0);
    lv_obj_set_ext_click_area(s, 3);
    lv_obj_add_event_cb(s, onSwatch, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    swatch[i] = s;
  }

  // Nachtmodus
  lv_obj_t* c4 = card(pg, X2, 82, W, 90);
  settingsHeader(c4, IC_MOON, "Nachtmodus");
  swNight = toggle(c4, 164, 7, 48, 26, cfg.s.nightEnabled, onNightSwitch, nullptr);
  lv_obj_t* nr = button(c4, 10, 38, 108, 22, 2, "", &nw_font_12, onNightRange);
  lbNightRange = btnLabel(nr);
  lbNightBright = label(c4, &nw_font_12, COL_MUTED, "");
  lv_obj_align(lbNightBright, LV_ALIGN_TOP_RIGHT, -12, 42);
  lv_label_set_text_fmt(lbNightBright, "Helligkeit %d %%", cfg.s.nightBrightness);
  nightRow = box(c4, 0, 60, W, 28);
  button(nightRow, 12, 0, 28, 24, 0, IC_MINUS, &nw_font_12, onNightStep, (void*)-1);
  slNight = slider(nightRow, 52, 8, 120, false, 1, 100, cfg.s.nightBrightness, onNightBright);
  button(nightRow, 184, 0, 28, 24, 0, IC_PLUS, &nw_font_12, onNightStep, (void*)1);
  lv_obj_set_style_opa(nightRow, cfg.s.nightEnabled ? LV_OPA_COVER : 115, 0);

  // Wetter-Ort
  lv_obj_t* c5 = card(pg, X1, 180, W, 64);
  lv_obj_add_flag(c5, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(c5, 44, LV_STATE_PRESSED);
  lv_obj_add_event_cb(c5, onCityCard, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* pi = label(c5, &nw_icon_24, COL_ACCENT, IC_PIN);
  lv_obj_align(pi, LV_ALIGN_LEFT_MID, 14, 0);
  lv_obj_t* pt = label(c5, &nw_font_14, COL_TEXT, "Wetter-Ort");
  lv_obj_set_pos(pt, 48, 13);
  lbCity = label(c5, &nw_font_12, COL_MUTED, "");
  lv_obj_set_pos(lbCity, 48, 34);
  lv_obj_set_width(lbCity, 146);
  lv_label_set_long_mode(lbCity, LV_LABEL_LONG_DOT);
  lv_obj_t* ch5 = label(c5, &nw_icon_18, COL_MUTED, IC_CHEV_R);
  lv_obj_align(ch5, LV_ALIGN_RIGHT_MID, -10, 0);

  // Display aus nach
  lv_obj_t* c6 = card(pg, X2, 180, W, 64);
  lv_obj_add_flag(c6, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(c6, 44, LV_STATE_PRESSED);
  lv_obj_add_event_cb(c6, onOffCard, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* di = label(c6, &nw_icon_24, COL_ACCENT, IC_DESKTOP);
  lv_obj_align(di, LV_ALIGN_LEFT_MID, 12, 0);
  lv_obj_t* dt = label(c6, &nw_font_14, COL_TEXT, "Display aus nach");
  lv_obj_set_pos(dt, 48, 13);
  lbOff = label(c6, &nw_font_12, COL_MUTED, "");
  lv_obj_set_pos(lbOff, 48, 34);
  lv_obj_set_width(lbOff, 146);
  lv_label_set_long_mode(lbOff, LV_LABEL_LONG_DOT);
  lv_obj_t* ch6 = label(c6, &nw_icon_18, COL_MUTED, IC_CHEV_R);
  lv_obj_align(ch6, LV_ALIGN_RIGHT_MID, -10, 0);
}

static void refreshSettings() {
  // WLAN
  if (netConnected()) setTextFmt(lbWifiSub, "Verbunden · %s", netSsid().c_str());
  else if (netConnectState() == 1) setText(lbWifiSub, "Verbinde …");
  else setText(lbWifiSub, cfg.s.wifiSsid.length() ? "Nicht verbunden" : "Antippen zum Einrichten");
  // Uhrfarbe
  for (int i = 0; i < 6; i++) {
    bool sel = i == cfg.s.clockColor;
    lv_obj_set_style_border_color(swatch[i], sel ? lv_color_white() : lv_color_black(), 0);
    lv_obj_set_style_border_opa(swatch[i], sel ? LV_OPA_COVER : 90, 0);
    lv_obj_set_style_outline_width(swatch[i], sel ? 2 : 0, 0);
    lv_obj_set_style_outline_color(swatch[i], C(COL_B3), 0);
    lv_obj_set_style_outline_pad(swatch[i], 1, 0);
  }
  // Nachtzeit
  setTextFmt(lbNightRange, "%s – %s", hhmm(cfg.s.nightFrom / 60, cfg.s.nightFrom % 60).c_str(),
                        hhmm(cfg.s.nightTo / 60, cfg.s.nightTo % 60).c_str());
  // Display aus
  setTextFmt(lbOff, "Tag %s · Nacht %s", OFF_TXT[cfg.s.displayOff], OFF_TXT[cfg.s.displayOffNight]);
  // Ort
  setText(lbCity, cfg.s.city.length() ? cfg.s.city.c_str() : "Antippen zum Auswählen");
}

// ---------------------------------------------------------------------------
// Wecker bearbeiten

static void updateEditOnce() {
  int h = lv_roller_get_selected(rlHour);
  int m = lv_roller_get_selected(rlMin);
  int32_t d = alarmOnceDayFor(h, m);
  int32_t today = timeValid() ? dayNumber(nowTime()) : d;
  String txt = String(IC_CALENDAR) + "  ";
  if (d == today) txt += "Nur heute · danach aus";
  else if (d == today + 1) txt += "Nur morgen, " + dateShort(d) + " · danach aus";
  else txt += "Nur am " + dateShort(d) + " · danach aus";
  lv_label_set_text(lbOnce, txt.c_str());
  styleBtn(btnOnce, editA.once ? 1 : 0);
  styleBtn(btnWeek, editA.once ? 0 : 1);
  if (editA.once) {
    lv_obj_clear_flag(onceBox, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(daysRow, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(onceBox, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(daysRow, LV_OBJ_FLAG_HIDDEN);
  }
  for (int i = 0; i < 7; i++) styleBtn(dayBtn[i], (editA.days & (1 << i)) ? 3 : 2);
}

static void onEditRoller(lv_event_t*) { updateEditOnce(); }
static void onEditMode(lv_event_t* e) {
  editA.once = (bool)(intptr_t)lv_event_get_user_data(e);
  updateEditOnce();
}
static void onEditDay(lv_event_t* e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e);
  editA.days ^= (1 << d);
  updateEditOnce();
}
static void onEditVol(lv_event_t* e) {
  editA.volume = lv_slider_get_value(lv_event_get_target(e));
  lv_label_set_text_fmt(lbEVol, "%d %%", editA.volume);
}

static void onEditSave(lv_event_t*) {
  editA.hour = lv_roller_get_selected(rlHour);
  editA.minute = lv_roller_get_selected(rlMin);
  int sel = lv_dropdown_get_selected(ddTone);
  editA.station = sel < (int)cfg.stations.size() ? sel : -1;
  editA.enabled = true;
  if (editA.once) editA.onceDay = alarmOnceDayFor(editA.hour, editA.minute);
  else if ((editA.days & 0x7F) == 0) editA.days = 0x7F;
  if (editIdx >= 0 && editIdx < (int)cfg.alarms.size()) cfg.alarms[editIdx] = editA;
  else if (cfg.alarms.size() < MAX_ALARMS) cfg.alarms.push_back(editA);
  configSave();
  setPage(2);
}

static void onEditCancel(lv_event_t*) { setPage(2); }

static void onEditDelete(lv_event_t*) {
  if (editIdx >= 0 && editIdx < (int)cfg.alarms.size()) cfg.alarms.erase(cfg.alarms.begin() + editIdx);
  configSave();
  setPage(2);
}

static void buildEdit() {
  scrEdit = lv_obj_create(nullptr);
  lv_obj_add_style(scrEdit, &sScreen, 0);
  lv_obj_clear_flag(scrEdit, LV_OBJ_FLAG_SCROLLABLE);
  lbEditTitle = label(scrEdit, &nw_font_14, COL_TEXT2, "Wecker bearbeiten");
  lv_obj_set_pos(lbEditTitle, 12, 12);

  lv_obj_t* lc = card(scrEdit, 12, 38, 150, 212);
  lv_obj_t* wz = label(lc, &nw_font_12, COL_MUTED, "Weckzeit");
  lv_obj_align(wz, LV_ALIGN_TOP_MID, 0, 7);
  String hOpts = rollerOpts(24, 1);
  String mOpts = rollerOpts(60, 1);
  rlHour = lv_roller_create(lc);
  lv_roller_set_options(rlHour, hOpts.c_str(), LV_ROLLER_MODE_NORMAL);  // INFINITE waere zu hoch (max. 8191 px)
  styleRoller(rlHour, &nw_font_40);
  lv_roller_set_visible_row_count(rlHour, 3);
  lv_obj_set_width(rlHour, 60);
  lv_obj_align(rlHour, LV_ALIGN_TOP_LEFT, 8, 30);
  lv_obj_add_event_cb(rlHour, onEditRoller, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_t* colon = label(lc, &nw_font_28, COL_ACCENT, ":");
  lv_obj_align(colon, LV_ALIGN_TOP_MID, 0, 100);
  rlMin = lv_roller_create(lc);
  lv_roller_set_options(rlMin, mOpts.c_str(), LV_ROLLER_MODE_NORMAL);
  styleRoller(rlMin, &nw_font_40);
  lv_roller_set_visible_row_count(rlMin, 3);
  lv_obj_set_width(rlMin, 60);
  lv_obj_align(rlMin, LV_ALIGN_TOP_RIGHT, -8, 30);
  lv_obj_add_event_cb(rlMin, onEditRoller, LV_EVENT_VALUE_CHANGED, nullptr);

  const int X = 174, W = 294;
  lv_obj_t* wl = label(scrEdit, &nw_font_12, COL_MUTED, "Wiederholen");
  lv_obj_set_pos(wl, X, 38);
  btnOnce = button(scrEdit, X, 56, 144, 30, 1, "Einmalig", &nw_font_14, onEditMode, (void*)1);
  btnWeek = button(scrEdit, X + 150, 56, 144, 30, 0, "Wochentage", &nw_font_14, onEditMode, (void*)0);
  onceBox = box(scrEdit, X, 96, W, 32);
  lv_obj_set_style_radius(onceBox, 8, 0);
  lv_obj_set_style_bg_color(onceBox, C(COL_B2), 0);
  lv_obj_set_style_bg_opa(onceBox, 36, 0);
  lv_obj_set_style_border_width(onceBox, 1, 0);
  lv_obj_set_style_border_color(onceBox, C(COL_ACCENT), 0);
  lv_obj_set_style_border_opa(onceBox, 77, 0);
  lbOnce = label(onceBox, &nw_font_12, COL_TEXT, "");
  lv_obj_align(lbOnce, LV_ALIGN_LEFT_MID, 10, 0);
  daysRow = box(scrEdit, X, 96, W, 32);
  static const char* dn[7] = {"Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"};
  for (int i = 0; i < 7; i++)
    dayBtn[i] = button(daysRow, i * 42, 0, 38, 30, 2, dn[i], &nw_font_14, onEditDay, (void*)(intptr_t)i);

  ddTone = lv_dropdown_create(scrEdit);
  lv_obj_set_pos(ddTone, X, 138);
  lv_obj_set_size(ddTone, W, 36);
  lv_obj_set_style_bg_color(ddTone, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(ddTone, 77, 0);
  lv_obj_set_style_border_width(ddTone, 1, 0);
  lv_obj_set_style_border_color(ddTone, C(COL_ACCENT), 0);
  lv_obj_set_style_border_opa(ddTone, 56, 0);
  lv_obj_set_style_radius(ddTone, 10, 0);
  lv_obj_set_style_text_font(ddTone, &nw_font_14, 0);
  lv_obj_set_style_text_color(ddTone, C(COL_TEXT), 0);
  lv_obj_set_style_pad_left(ddTone, 12, 0);
  lv_obj_set_style_pad_ver(ddTone, 9, 0);
  lv_dropdown_set_symbol(ddTone, LV_SYMBOL_DOWN);
  lv_obj_t* ddl = lv_dropdown_get_list(ddTone);
  lv_obj_set_style_bg_color(ddl, C(0x0E2440), 0);
  lv_obj_set_style_border_color(ddl, C(COL_ACCENT), 0);
  lv_obj_set_style_text_font(ddl, &nw_font_16, 0);
  lv_obj_set_style_text_color(ddl, C(COL_TEXT), 0);
  lv_obj_set_style_max_height(ddl, 200, 0);
  lv_obj_set_style_bg_color(ddl, C(COL_B3), LV_PART_SELECTED | LV_STATE_CHECKED);

  lv_obj_t* vl = label(scrEdit, &nw_font_12, COL_MUTED, "Lautstärke · sanft lauter werdend");
  lv_obj_set_pos(vl, X, 186);
  lbEVol = label(scrEdit, &nw_font_12, COL_TEXT, "");
  lv_obj_align(lbEVol, LV_ALIGN_TOP_RIGHT, -12, 186);
  slEVol = slider(scrEdit, X + 12, 214, W - 24, true, 5, 100, 50, onEditVol);

  btnDel = button(scrEdit, 12, 264, 108, 44, 0, IC_TRASH " Löschen", &nw_font_14, onEditDelete);
  lv_obj_set_style_text_color(btnDel, C(COL_RED), 0);
  button(scrEdit, 198, 264, 120, 44, 0, "Abbrechen", &nw_font_14, onEditCancel);
  button(scrEdit, 328, 264, 140, 44, 1, IC_CHECK " Speichern", &nw_font_16, onEditSave);
}

static void openEdit(int idx) {
  editIdx = idx;
  if (idx >= 0 && idx < (int)cfg.alarms.size()) {
    editA = cfg.alarms[idx];
    lv_label_set_text(lbEditTitle, "Wecker bearbeiten");
    lv_obj_clear_flag(btnDel, LV_OBJ_FLAG_HIDDEN);
  } else {
    if (cfg.alarms.size() >= MAX_ALARMS) return;
    editA = Alarm();
    editA.once = true;
    editA.hour = 7;
    editA.minute = 0;
    editA.station = cfg.s.lastStation;
    editA.volume = 50;
    lv_label_set_text(lbEditTitle, "Neuer Wecker");
    lv_obj_add_flag(btnDel, LV_OBJ_FLAG_HIDDEN);
  }
  String opts;
  for (auto& s : cfg.stations) {
    opts += s.name;
    opts += "\n";
  }
  opts += "Signalton";
  lv_dropdown_set_options(ddTone, opts.c_str());
  int sel = (editA.station >= 0 && editA.station < (int)cfg.stations.size()) ? editA.station : (int)cfg.stations.size();
  lv_dropdown_set_selected(ddTone, sel);
  lv_slider_set_value(slEVol, editA.volume, LV_ANIM_OFF);
  lv_label_set_text_fmt(lbEVol, "%d %%", editA.volume);
  lv_scr_load(scrEdit);
  lv_obj_update_layout(scrEdit);
  lv_roller_set_selected(rlHour, editA.hour, LV_ANIM_OFF);
  lv_roller_set_selected(rlMin, editA.minute, LV_ANIM_OFF);
  updateEditOnce();
}

// ---------------------------------------------------------------------------
// Wecker klingelt

static void onSnoozeBtn(lv_event_t*) { alarmSnooze(); }
static void onStopBtn(lv_event_t*) { alarmStop(); }

static void ringAnim(void* o, int32_t v) { lv_obj_set_style_border_opa((lv_obj_t*)o, v, 0); }

static void buildRing() {
  scrRing = lv_obj_create(nullptr);
  lv_obj_clear_flag(scrRing, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(scrRing, C(0x1D4F86), 0);
  lv_obj_set_style_bg_grad_color(scrRing, C(0x050C18), 0);
  lv_obj_set_style_bg_grad_dir(scrRing, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_opa(scrRing, LV_OPA_COVER, 0);
  ringCircle = box(scrRing, 115, -12, 250, 250);
  lv_obj_set_style_radius(ringCircle, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(ringCircle, 2, 0);
  lv_obj_set_style_border_color(ringCircle, C(COL_ACCENT), 0);
  lv_obj_set_style_border_opa(ringCircle, 60, 0);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, ringCircle);
  lv_anim_set_exec_cb(&a, ringAnim);
  lv_anim_set_values(&a, 30, 140);
  lv_anim_set_time(&a, 1200);
  lv_anim_set_playback_time(&a, 1200);
  lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
  lv_anim_start(&a);

  lv_obj_t* hdr = label(scrRing, &nw_font_12, COL_ACCENT, IC_BELL "  WECKER");
  lv_obj_set_style_text_letter_space(hdr, 2, 0);
  lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 20);
  bigClockCreate(clkRing, scrRing, &nw_gclock_100, 0, COL_TEXT);
  lv_obj_align(clkRing.box, LV_ALIGN_TOP_MID, 0, 42);
  lbRingSub = label(scrRing, &nw_font_14, COL_TEXT2, "");
  lv_obj_align(lbRingSub, LV_ALIGN_TOP_MID, 0, 158);

  lv_obj_t* sb = button(scrRing, 16, 236, 300, 68, 1, nullptr, nullptr, onSnoozeBtn);
  lv_obj_t* zz = label(sb, &nw_font_20, COL_DARK, "Zz");
  lv_obj_align(zz, LV_ALIGN_LEFT_MID, 70, 0);
  lv_obj_t* st = label(sb, &nw_font_20, COL_DARK, "Schlummern");
  lv_obj_align(st, LV_ALIGN_LEFT_MID, 108, -9);
  lbSnoozeSub = label(sb, &nw_font_12, COL_DARK, "");
  lv_obj_align(lbSnoozeSub, LV_ALIGN_LEFT_MID, 108, 13);
  button(scrRing, 328, 236, 136, 68, 0, "Aus", &nw_font_20, onStopBtn);
}

static void prepareRing() {
  int idx = alarmRingingIndex();
  if (idx < 0 || idx >= (int)cfg.alarms.size()) return;
  const Alarm& a = cfg.alarms[idx];
  bigClockSet(clkRing, a.hour, a.minute);
  struct tm t = localTm(nowTime());
  String s = String(WEEKDAY_LONG[t.tm_wday]) + ", " + t.tm_mday + ". " + MONTH_LONG[t.tm_mon] + " · " + stationName(a.station);
  lv_label_set_text(lbRingSub, s.c_str());
  lv_label_set_text_fmt(lbSnoozeSub, "%d Minuten", cfg.s.snooze);
}

// ---------------------------------------------------------------------------
// Nachtansicht

static void onNightTap(lv_event_t*) {
  setPage(0);
}

static void buildNight() {
  scrNight = lv_obj_create(nullptr);
  lv_obj_clear_flag(scrNight, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(scrNight, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(scrNight, LV_OPA_COVER, 0);
  lv_obj_add_flag(scrNight, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(scrNight, onNightTap, LV_EVENT_CLICKED, nullptr);
  lbNDate = label(scrNight, &nw_font_32, COL_NIGHT_TXT, "");
  lv_obj_align(lbNDate, LV_ALIGN_TOP_MID, 0, 12);
  // Raumtemperatur rechts neben dem Datum (nur mit Sensor)
  lbNTemp = label(scrNight, &nw_font_32, COL_NIGHT_TXT, "");
  lv_obj_align(lbNTemp, LV_ALIGN_TOP_RIGHT, -14, 12);
  lv_obj_add_flag(lbNTemp, LV_OBJ_FLAG_HIDDEN);
  // Nachtuhr: grosse Ziffern auf festen Plaetzen, mittig
  bigClockCreate(clkNight, scrNight, &nw_gclock_168, 0, 0x3A78B5);
  lv_obj_align(clkNight.box, LV_ALIGN_CENTER, 0, 10);
  // bei einstelliger Stunde (z. B. 7:03) passt eine deutlich groessere Schrift in die Breite
  bigClockCreate(clkNightBig, scrNight, &nw_gclock_212, 0, 0x3A78B5);
  lv_obj_align(clkNightBig.box, LV_ALIGN_CENTER, 0, 12);
  lv_obj_add_flag(clkNightBig.box, LV_OBJ_FLAG_HIDDEN);
  lbNAlarm = label(scrNight, &nw_font_14, COL_NIGHT_TXT, "");
  lv_obj_align(lbNAlarm, LV_ALIGN_BOTTOM_LEFT, 18, -14);
  lbNRadio = label(scrNight, &nw_font_14, COL_NIGHT_TXT, "");
  lv_obj_align(lbNRadio, LV_ALIGN_BOTTOM_RIGHT, -18, -14);
}

// gedaempfte Uhrfarben fuer die Nacht (passend zu CLOCK_COLORS)
static const uint32_t NIGHT_COLORS[6] = {0x3A78B5, 0x8A929C, 0xA07A36, 0xA8443A, 0x7462B0, 0x3A93A6};

// ---------------------------------------------------------------------------
// Dialoge

static void closeModal() {
  if (modal) lv_obj_del_async(modal);  // nie im eigenen Ereignis loeschen
  modal = nullptr;
  dlgList = dlgStatus = dlgTa = dlgKb = nullptr;
  dlgSensor = nullptr;
  dlgKind = 0;
  refreshSettings();
}
static void onCloseModal(lv_event_t*) { closeModal(); }

static lv_obj_t* newModal(const char* title) {
  if (modal) closeModal();
  modal = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(modal);
  lv_obj_set_size(modal, SCR_W, SCR_H);
  lv_obj_add_style(modal, &sScreen, 0);
  lv_obj_clear_flag(modal, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(modal, LV_OBJ_FLAG_CLICKABLE);
  if (title) {
    lv_obj_t* t = label(modal, &nw_font_20, COL_TEXT, title);
    lv_obj_set_pos(t, 14, 12);
    button(modal, 420, 8, 48, 38, 0, IC_CLOSE, &nw_icon_18, onCloseModal);
  }
  return modal;
}

// Deutsche Tastatur
static const char* kbLower[] = {"1#", "q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "ü", LV_SYMBOL_BACKSPACE, "\n",
                                "ABC", "a", "s", "d", "f", "g", "h", "j", "k", "l", "ö", "ä", "\n",
                                "y", "x", "c", "v", "b", "n", "m", "ß", "-", ".", ",", "\n",
                                LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""};
static const char* kbUpper[] = {"1#", "Q", "W", "E", "R", "T", "Z", "U", "I", "O", "P", "Ü", LV_SYMBOL_BACKSPACE, "\n",
                                "abc", "A", "S", "D", "F", "G", "H", "J", "K", "L", "Ö", "Ä", "\n",
                                "Y", "X", "C", "V", "B", "N", "M", "_", "-", ".", ",", "\n",
                                LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""};
static const char* kbSpecial[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "+", LV_SYMBOL_BACKSPACE, "\n",
                                  "abc", "@", "#", "&", "%", "/", "(", ")", "=", "?", "!", "\n",
                                  "\"", "'", "*", ":", ";", "_", "€", "$", "<", ">", "\\", "\n",
                                  LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_OK, ""};
#define KF LV_KEYBOARD_CTRL_BTN_FLAGS
// Jede Taste loest erst beim Loslassen aus und wiederholt sich nicht.
// So entstehen keine doppelten Zeichen, wenn der Finger etwas verrutscht oder laenger drueckt.
#define K(w) ((lv_btnmatrix_ctrl_t)((int)LV_BTNMATRIX_CTRL_CLICK_TRIG | (int)LV_BTNMATRIX_CTRL_NO_REPEAT | (w)))
static const lv_btnmatrix_ctrl_t kbCtrlText[] = {
    KF | 5, K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), KF | 6,
    KF | 6, K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4),
    K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4),
    KF | 4, K(12), KF | 4, KF | 6};
static const lv_btnmatrix_ctrl_t kbCtrlSpecial[] = {
    K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), KF | 6,
    KF | 6, K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4),
    K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4), K(4),
    KF | 4, K(12), KF | 4, KF | 6};

static lv_obj_t* makeKeyboard(lv_obj_t* parent, lv_obj_t* ta) {
  lv_obj_t* kb = lv_keyboard_create(parent);
  lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_LOWER, kbLower, kbCtrlText);
  lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_UPPER, kbUpper, kbCtrlText);
  lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_SPECIAL, kbSpecial, kbCtrlSpecial);
  lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_TEXT_LOWER);
  lv_obj_set_size(kb, SCR_W, 196);
  lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_bg_color(kb, C(0x07111F), 0);
  lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_all(kb, 4, 0);
  lv_obj_set_style_pad_gap(kb, 4, 0);
  lv_obj_set_style_text_font(kb, &nw_font_16, LV_PART_ITEMS);
  lv_obj_set_style_text_color(kb, C(COL_TEXT), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(kb, lv_color_white(), LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(kb, 30, LV_PART_ITEMS);
  lv_obj_set_style_radius(kb, 8, LV_PART_ITEMS);
  lv_obj_set_style_border_width(kb, 0, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(kb, C(COL_B3), LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_bg_opa(kb, 140, LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(kb, C(COL_B2), LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_keyboard_set_textarea(kb, ta);
  return kb;
}

static lv_obj_t* makeTextarea(lv_obj_t* parent, int x, int y, int w, const char* hint) {
  lv_obj_t* ta = lv_textarea_create(parent);
  lv_obj_set_pos(ta, x, y);
  lv_obj_set_size(ta, w, 44);
  lv_textarea_set_one_line(ta, true);
  lv_textarea_set_placeholder_text(ta, hint);
  lv_obj_set_style_text_font(ta, &nw_font_16, 0);
  lv_obj_set_style_text_color(ta, C(COL_TEXT), 0);
  lv_obj_set_style_bg_color(ta, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(ta, 110, 0);
  lv_obj_set_style_border_color(ta, C(COL_ACCENT), 0);
  lv_obj_set_style_border_width(ta, 1, 0);
  lv_obj_set_style_radius(ta, 10, 0);
  lv_obj_set_style_pad_ver(ta, 11, 0);
  lv_obj_set_style_text_color(ta, C(COL_DIM), LV_PART_TEXTAREA_PLACEHOLDER);
  lv_obj_add_state(ta, LV_STATE_FOCUSED);
  return ta;
}

// ---- WLAN ----
static void onWifiRescan(lv_event_t*) {
  netStartScan();
  lastScanShown = -1;
  if (dlgList) {
    lv_obj_clean(dlgList);
    lv_obj_t* l = label(dlgList, &nw_font_14, COL_MUTED, "Suche Netzwerke …");
    lv_obj_set_style_pad_all(l, 12, 0);
  }
}

static void openPassDialog(const String& ssid);

static void onOnlineUpdate(lv_event_t*) {
  if (!netConnected()) {
    if (dlgStatus) lv_label_set_text(dlgStatus, "Kein WLAN – Update nicht möglich");
    return;
  }
  closeModal();
  netStartOnlineUpdate();
}

static void onWifiPick(lv_event_t* e) {
  lv_obj_t* row = lv_event_get_current_target(e);
  lv_obj_t* lbl = lv_obj_get_child(row, 1);
  String ssid = lv_label_get_text(lbl);
  bool secure = (bool)(intptr_t)lv_event_get_user_data(e);
  if (secure) openPassDialog(ssid);
  else {
    netConnect(ssid, "");
    lastConnShown = -1;
    if (dlgStatus) lv_label_set_text_fmt(dlgStatus, "Verbinde mit %s …", ssid.c_str());
  }
}

static void fillWifiList() {
  if (!dlgList) return;
  lv_obj_clean(dlgList);
  auto list = netScanResults();
  if (list.empty()) {
    lv_obj_t* l = label(dlgList, &nw_font_14, COL_MUTED, "Keine Netzwerke gefunden.");
    lv_obj_set_style_pad_all(l, 12, 0);
    return;
  }
  for (auto& w : list) {
    lv_obj_t* row = lv_obj_create(dlgList);
    lv_obj_remove_style_all(row);
    lv_obj_add_style(row, &sRow, 0);
    lv_obj_set_size(row, lv_pct(100), 42);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(row, 60, LV_STATE_PRESSED);
    lv_obj_add_event_cb(row, onWifiPick, LV_EVENT_CLICKED, (void*)(intptr_t)w.secure);
    int bars = w.rssi > -55 ? 4 : w.rssi > -65 ? 3 : w.rssi > -75 ? 2 : 1;
    lv_obj_t* ic = label(row, &nw_font_14, bars >= 3 ? COL_ACCENT : COL_DIM, IC_WIFI);
    lv_obj_align(ic, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_t* l = label(row, &nw_font_16, COL_TEXT, w.ssid.c_str());
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 42, 0);
    lv_obj_set_width(l, 340);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    if (w.secure) {
      lv_obj_t* lk = label(row, &nw_font_14, COL_MUTED, IC_LOCK);
      lv_obj_align(lk, LV_ALIGN_RIGHT_MID, -12, 0);
    }
  }
}

static void openWifiDialog(bool scan) {
  newModal("WLAN");
  dlgKind = 1;
  dlgStatus = label(modal, &nw_font_12, COL_MUTED, "");
  lv_obj_set_pos(dlgStatus, 14, 40);
  lv_obj_set_width(dlgStatus, 400);
  lv_label_set_long_mode(dlgStatus, LV_LABEL_LONG_DOT);
  dlgList = card(modal, 12, 60, 456, 176);
  lv_obj_add_flag(dlgList, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(dlgList, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_clip_corner(dlgList, true, 0);
  button(modal, 12, 266, 160, 44, 0, IC_SYNC " Neu suchen", &nw_font_14, onWifiRescan);
  lv_obj_t* ub = button(modal, 182, 266, 156, 44, 0, LV_SYMBOL_DOWNLOAD " Update holen", &nw_font_14, onOnlineUpdate);
  if (cfg.s.updateUrl.length() < 8) lv_obj_add_flag(ub, LV_OBJ_FLAG_HIDDEN);
  button(modal, 348, 266, 120, 44, 1, "Fertig", &nw_font_14, onCloseModal);
  lv_obj_t* ver = label(modal, &nw_font_12, COL_MUTED, "");
  lv_label_set_text_fmt(ver, "Version " NW_VERSION " · %u kB", (unsigned)(freeInternalKb()));
  lv_obj_align(ver, LV_ALIGN_TOP_RIGHT, -76, 20);
  dlgSensor = label(modal, &nw_font_12, COL_MUTED, climateDiag());
  lv_obj_set_pos(dlgSensor, 16, 243);
  lv_obj_set_width(dlgSensor, 448);
  lv_label_set_long_mode(dlgSensor, LV_LABEL_LONG_DOT);
  lastConnShown = -1;
  if (scan) onWifiRescan(nullptr);
  else {
    lastScanShown = 2;
    fillWifiList();
  }
}

static void onPassEye(lv_event_t* e) {
  if (!dlgTa) return;
  bool pw = !lv_textarea_get_password_mode(dlgTa);
  lv_textarea_set_password_mode(dlgTa, pw);
  lv_label_set_text(btnLabel(lv_event_get_target(e)), pw ? LV_SYMBOL_EYE_OPEN : LV_SYMBOL_EYE_CLOSE);
}

static void doPassConnect() {
  String pass = lv_textarea_get_text(dlgTa);
  String ssid = dlgSsid;
  openWifiDialog(false);
  netConnect(ssid, pass);
  lastConnShown = -1;
  lv_label_set_text_fmt(dlgStatus, "Verbinde mit %s …", ssid.c_str());
}

static void onPassConnect(lv_event_t*) { doPassConnect(); }
static void onPassKb(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_READY) doPassConnect();
}

static void openPassDialog(const String& ssid) {
  dlgSsid = ssid;
  newModal(nullptr);
  dlgKind = 2;
  lv_obj_t* t = label(modal, &nw_font_14, COL_TEXT2, "");
  lv_label_set_text_fmt(t, "Passwort für %s", ssid.c_str());
  lv_obj_set_pos(t, 12, 8);
  lv_obj_set_width(t, 400);
  lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
  button(modal, 420, 4, 48, 30, 0, IC_CLOSE, &nw_icon_18, onCloseModal);
  dlgTa = makeTextarea(modal, 12, 38, 300, "Passwort");
  lv_textarea_set_password_mode(dlgTa, false);  // sichtbar, damit Tippfehler auffallen
  if (ssid == cfg.s.wifiSsid && cfg.s.wifiPass.length()) lv_textarea_set_text(dlgTa, cfg.s.wifiPass.c_str());
  button(modal, 318, 38, 44, 44, 0, LV_SYMBOL_EYE_CLOSE, &nw_font_16, onPassEye);
  button(modal, 368, 38, 100, 44, 1, "Verbinden", &nw_font_14, onPassConnect);
  dlgKb = makeKeyboard(modal, dlgTa);
  lv_obj_add_event_cb(dlgKb, onPassKb, LV_EVENT_READY, nullptr);
}

// ---- Wetter-Ort ----
static void doCitySearch() {
  if (!dlgTa) return;
  String q = lv_textarea_get_text(dlgTa);
  q.trim();
  if (q.length() < 2) return;
  if (!netConnected()) {
    lv_label_set_text(dlgStatus, "Kein WLAN – bitte zuerst verbinden.");
    return;
  }
  geoSearch(q);
  lastGeoShown = -1;
  lv_label_set_text(dlgStatus, "Suche …");
}

static void onCitySearch(lv_event_t*) { doCitySearch(); }
static void onCityKb(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_READY) doCitySearch();
}

static std::vector<GeoResult> geoShown;
static void onCityPick(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i < 0 || i >= (int)geoShown.size()) return;
  cfg.s.city = geoShown[i].name;
  cfg.s.lat = geoShown[i].lat;
  cfg.s.lon = geoShown[i].lon;
  configSave();
  weatherRefresh();
  closeModal();
}

static void showCityResults() {
  geoShown = geoResults();
  if (dlgKb) {
    lv_obj_del(dlgKb);
    dlgKb = nullptr;
  }
  if (!dlgList) {
    dlgList = card(modal, 12, 112, 456, 198);
    lv_obj_add_flag(dlgList, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(dlgList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_clip_corner(dlgList, true, 0);
  }
  lv_obj_clean(dlgList);
  if (geoShown.empty()) {
    lv_label_set_text(dlgStatus, "Kein Ort gefunden. Anders schreiben?");
    return;
  }
  lv_label_set_text(dlgStatus, "Ort antippen:");
  for (size_t i = 0; i < geoShown.size(); i++) {
    lv_obj_t* row = lv_obj_create(dlgList);
    lv_obj_remove_style_all(row);
    lv_obj_add_style(row, &sRow, 0);
    lv_obj_set_size(row, lv_pct(100), 44);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(row, 60, LV_STATE_PRESSED);
    lv_obj_add_event_cb(row, onCityPick, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    lv_obj_t* l = label(row, &nw_font_16, COL_TEXT, geoShown[i].name.c_str());
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, -8);
    lv_obj_t* r = label(row, &nw_font_12, COL_MUTED, geoShown[i].region.c_str());
    lv_obj_align(r, LV_ALIGN_LEFT_MID, 14, 11);
  }
}

static void openCityDialog() {
  newModal(nullptr);
  dlgKind = 3;
  lv_obj_t* t = label(modal, &nw_font_14, COL_TEXT2, "Wetter-Ort suchen");
  lv_obj_set_pos(t, 12, 8);
  button(modal, 420, 4, 48, 30, 0, IC_CLOSE, &nw_icon_18, onCloseModal);
  dlgTa = makeTextarea(modal, 12, 38, 340, "Ort, z. B. Köln");
  if (cfg.s.city.length()) lv_textarea_set_text(dlgTa, cfg.s.city.c_str());
  button(modal, 360, 38, 108, 44, 1, "Suchen", &nw_font_14, onCitySearch);
  dlgStatus = label(modal, &nw_font_12, COL_MUTED, "");
  lv_obj_set_pos(dlgStatus, 14, 90);
  dlgKb = makeKeyboard(modal, dlgTa);
  lv_obj_set_height(dlgKb, 190);
  lv_obj_add_event_cb(dlgKb, onCityKb, LV_EVENT_READY, nullptr);
  lastGeoShown = geoState();
}

// ---- Nachtzeit ----
static void onNightOk(lv_event_t*) {
  cfg.s.nightFrom = lv_roller_get_selected(rlNFh) * 60 + lv_roller_get_selected(rlNFm) * 5;
  cfg.s.nightTo = lv_roller_get_selected(rlNTh) * 60 + lv_roller_get_selected(rlNTm) * 5;
  configSave();
  closeModal();
}

static lv_obj_t* smallRoller(lv_obj_t* p, int x, int y, const String& opts, int sel) {
  lv_obj_t* r = lv_roller_create(p);
  lv_roller_set_options(r, opts.c_str(), LV_ROLLER_MODE_INFINITE);
  styleRoller(r, &nw_font_28);
  setRollerSpacing(r, 18);
  lv_roller_set_visible_row_count(r, 3);
  lv_obj_set_width(r, 64);
  lv_obj_set_pos(r, x, y);
  lv_roller_set_selected(r, sel, LV_ANIM_OFF);
  return r;
}

// ---- Raumtemperatur angleichen ----
static lv_obj_t *lbTMeas, *lbTOff, *lbTShow;
static void fmtC(char* b, size_t n, const char* pre, float v, bool sign = false) {
  snprintf(b, n, sign ? "%s%+.1f °C" : "%s%.1f °C", pre, v);
  for (char* p = b; *p; p++)
    if (*p == '.') *p = ',';
}
static void refreshTempDialog() {
  if (dlgKind != 6) return;
  char b[48];
  if (climateOk()) fmtC(b, sizeof(b), "Gemessen: ", climateTempRaw());
  else snprintf(b, sizeof(b), "Gemessen: –");
  setText(lbTMeas, b);
  fmtC(b, sizeof(b), "", cfg.s.tempOffset10 / 10.0f, true);
  if (cfg.s.tempOffset10 == 0) snprintf(b, sizeof(b), "0,0 °C");
  setText(lbTOff, b);
  if (climateOk()) {
    char h[24];
    fmtC(b, sizeof(b), "Angezeigt: ", climateTemp());
    snprintf(h, sizeof(h), " · %d %%", (int)lroundf(climateHum()));
    strncat(b, h, sizeof(b) - strlen(b) - 1);
  } else snprintf(b, sizeof(b), "Angezeigt: –");
  setText(lbTShow, b);
}
static void onTempStep(lv_event_t* e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e);
  int v = cfg.s.tempOffset10 + d * 5;  // Schritte von 0,5 °C
  if (v < -100) v = -100;
  if (v > 100) v = 100;
  cfg.s.tempOffset10 = v;
  configSave();
  refreshTempDialog();
  updateRoom();
}
static void openTempDialog() {
  newModal("Raumtemperatur angleichen");
  dlgKind = 6;
  lv_obj_t* c = card(modal, 12, 56, 456, 150);
  lbTMeas = label(c, &nw_font_14, COL_TEXT2, "");
  lv_obj_set_pos(lbTMeas, 16, 12);
  lv_obj_t* k = label(c, &nw_font_14, COL_TEXT, "Korrektur");
  lv_obj_set_pos(k, 16, 62);
  button(c, 170, 50, 56, 48, 0, IC_MINUS, &nw_icon_18, onTempStep, (void*)-1);
  lbTOff = label(c, &nw_font_20, COL_TEXT, "");
  lv_obj_set_width(lbTOff, 120);
  lv_obj_set_style_text_align(lbTOff, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(lbTOff, 232, 62);
  button(c, 358, 50, 56, 48, 0, IC_PLUS, &nw_icon_18, onTempStep, (void*)1);
  lbTShow = label(c, &nw_font_14, COL_ACCENT, "");
  lv_obj_set_pos(lbTShow, 16, 116);
  lv_obj_t* hint = label(modal, &nw_font_12, COL_MUTED, "Mit einem Thermometer daneben vergleichen. Die Luftfeuchte wird mit umgerechnet.");
  lv_obj_set_pos(hint, 16, 216);
  lv_obj_set_width(hint, 448);
  lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
  button(modal, 328, 264, 140, 44, 1, IC_CHECK " Fertig", &nw_font_14, onCloseModal);
  refreshTempDialog();
}

static void openOffDialog() {
  newModal("Display ausschalten nach");
  dlgKind = 5;
  const char* titles[2] = {"Tagsüber", "Im Nachtmodus"};
  const char* icons[2] = {IC_SUN, IC_MOON};
  for (int r = 0; r < 2; r++) {
    lv_obj_t* c = card(modal, 12, 56 + r * 100, 456, 92);
    lv_obj_t* ic = label(c, &nw_icon_18, COL_ACCENT, icons[r]);
    lv_obj_set_pos(ic, 14, 11);
    lv_obj_t* t = label(c, &nw_font_16, COL_TEXT, titles[r]);
    lv_obj_set_pos(t, 42, 10);
    for (int i = 0; i < 4; i++) {
      lv_obj_t* b = button(c, 12 + i * 110, 40, 102, 40, 2, OFF_TXT[i], &nw_font_16, onOffChip,
                           (void*)(intptr_t)(r ? 10 + i : i));
      if (r) offNight[i] = b;
      else offDay[i] = b;
    }
  }
  if (!cfg.s.nightEnabled) {
    lv_obj_t* h = label(modal, &nw_font_12, COL_MUTED, "Nachtmodus ist ausgeschaltet");
    lv_obj_align(h, LV_ALIGN_TOP_RIGHT, -26, 168);
  }
  lv_obj_t* hint = label(modal, &nw_font_12, COL_MUTED, "Antippen schaltet das Display wieder ein.");
  lv_obj_set_pos(hint, 16, 280);
  button(modal, 328, 264, 140, 44, 1, IC_CHECK " Fertig", &nw_font_14, onCloseModal);
  refreshOffDialog();
}

static void openNightDialog() {
  newModal("Nachtmodus-Zeit");
  dlgKind = 4;
  String h = rollerOpts(24, 1), m;
  for (int i = 0; i < 60; i += 5) {
    if (m.length()) m += "\n";
    m += two(i);
  }
  lv_obj_t* c1 = card(modal, 12, 56, 220, 196);
  lv_obj_t* l1 = label(c1, &nw_font_14, COL_MUTED, "von");
  lv_obj_align(l1, LV_ALIGN_TOP_MID, 0, 8);
  rlNFh = smallRoller(c1, 26, 34, h, cfg.s.nightFrom / 60);
  lv_obj_t* k1 = label(c1, &nw_font_28, COL_ACCENT, ":");
  lv_obj_align(k1, LV_ALIGN_TOP_MID, 0, 90);
  rlNFm = smallRoller(c1, 130, 34, m, (cfg.s.nightFrom % 60) / 5);
  lv_obj_t* c2 = card(modal, 248, 56, 220, 196);
  lv_obj_t* l2 = label(c2, &nw_font_14, COL_MUTED, "bis");
  lv_obj_align(l2, LV_ALIGN_TOP_MID, 0, 8);
  rlNTh = smallRoller(c2, 26, 34, h, cfg.s.nightTo / 60);
  lv_obj_t* k2 = label(c2, &nw_font_28, COL_ACCENT, ":");
  lv_obj_align(k2, LV_ALIGN_TOP_MID, 0, 90);
  rlNTm = smallRoller(c2, 130, 34, m, (cfg.s.nightTo % 60) / 5);
  button(modal, 198, 264, 120, 44, 0, "Abbrechen", &nw_font_14, onCloseModal);
  button(modal, 328, 264, 140, 44, 1, IC_CHECK " Übernehmen", &nw_font_14, onNightOk);
}

// ---- Update-Anzeige ----
static void showUpdateOverlay() {
  if (ovUpdate) return;
  ovUpdate = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(ovUpdate);
  lv_obj_set_size(ovUpdate, SCR_W, SCR_H);
  lv_obj_add_style(ovUpdate, &sScreen, 0);
  lv_obj_add_flag(ovUpdate, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* t = label(ovUpdate, &nw_font_20, COL_TEXT, "Firmware-Update");
  lv_obj_align(t, LV_ALIGN_CENTER, 0, -50);
  ovUpdLabel = label(ovUpdate, &nw_font_14, COL_TEXT2, "");
  lv_obj_align(ovUpdLabel, LV_ALIGN_CENTER, 0, -12);
  ovUpdBar = lv_bar_create(ovUpdate);
  lv_obj_set_size(ovUpdBar, 360, 16);
  lv_obj_align(ovUpdBar, LV_ALIGN_CENTER, 0, 30);
  lv_obj_set_style_bg_color(ovUpdBar, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(ovUpdBar, 115, 0);
  lv_obj_set_style_bg_color(ovUpdBar, C(COL_B2), LV_PART_INDICATOR);
  lv_obj_t* h = label(ovUpdate, &nw_font_12, COL_MUTED, "Bitte nicht ausschalten.");
  lv_obj_align(h, LV_ALIGN_CENTER, 0, 64);
}

// ---------------------------------------------------------------------------
// Laufende Aktualisierung (alle 250 ms)

static void updateStart(const struct tm& t, bool tv, const RadioStatus& rs) {
  updateRoom();
  // Uhr
  if (tv) {
    if (t.tm_min != lastMinuteShown) {
      lastMinuteShown = t.tm_min;
      bigClockSet(clkStart, t.tm_hour, t.tm_min);
      bool big = t.tm_hour < 10;
      bigClockSet(big ? clkNightBig : clkNight, t.tm_hour, t.tm_min);
      setHidden(clkNightBig.box, !big);
      setHidden(clkNight.box, big);
    }
    String d = String(WEEKDAY_LONG[t.tm_wday]) + ", " + t.tm_mday + ". " + MONTH_LONG[t.tm_mon];
    if (d != lastDateShown) {
      lastDateShown = d;
      setText(lbDate, d.c_str());
      // Nachtmodus: kurzes Datum, damit Platz fuer die Temperatur bleibt
      char nd[40];
      snprintf(nd, sizeof(nd), "%s, %d.%d.", WEEKDAY_LONG[t.tm_wday], t.tm_mday, t.tm_mon + 1);
      setText(lbNDate, nd);
    }
  } else {
    const char* msg = netConnected() ? "Uhrzeit wird geholt …" : "Bitte WLAN einrichten";
    setText(lbDate, msg);
    bigClockSet(clkStart, -1, 0);
    lastMinuteShown = -1;
    lastDateShown = "";
  }
  // WLAN- und Radio-Anzeige
  setColor(lbWifi, netConnected() ? COL_ACCENT : 0x4A6A8A);
  if (rs.active) {
    String s = String(IC_MUSIC) + " " + rs.name;
    if (strcmp(lv_label_get_text(lbRadioInd), s.c_str())) setText(lbRadioInd, s.c_str());
    setHidden(lbRadioInd, false);
  } else {
    setHidden(lbRadioInd, true);
  }
  // Wetter
  WeatherData w = weatherGet();
  if (cfg.s.city.isEmpty()) {
    setText(lbWIcon, IC_CLOUD);
    setColor(lbWIcon, 0x4A6A8A);
    setText(lbWTemp, "–");
    setText(lbWDesc, "");
    setText(lbWSub, "Ort in Einstellungen wählen");
  } else if (!w.valid) {
    setText(lbWIcon, IC_CLOUD);
    setColor(lbWIcon, 0x4A6A8A);
    setText(lbWTemp, "…");
    setText(lbWDesc, "");
    setText(lbWSub, cfg.s.city.c_str());
  } else {
    setText(lbWIcon, weatherIcon(w.code, w.isDay));
    setColor(lbWIcon, COL_ACCENT);
    setTextFmt(lbWTemp, "%d°", (int)lroundf(w.temp));
    setText(lbWDesc, weatherText(w.code));
    setTextFmt(lbWSub, "%d° / %d° · %s", (int)lroundf(w.tmax), (int)lroundf(w.tmin), cfg.s.city.c_str());
  }
  lv_obj_align_to(lbWDesc, lbWTemp, LV_ALIGN_OUT_RIGHT_BOTTOM, 8, -6);
  // Naechster Wecker
  time_t when;
  int idx;
  String a2, a3, n1 = "Nächster Wecker";
  if (alarmSnoozing()) {
    struct tm s = localTm(alarmSnoozeUntil());
    n1 = "Schlummern bis";
    a2 = hhmm(s.tm_hour, s.tm_min);
    a3 = "Lange drücken: beenden";
  } else if (tv && alarmNext(when, idx)) {
    struct tm s = localTm(when);
    a2 = String(WEEKDAY_SHORT[s.tm_wday]) + " " + hhmm(s.tm_hour, s.tm_min);
    long diff = (long)(when - nowTime()) / 60 + 1;
    long dd = diff / 1440, hh = (diff % 1440) / 60, mm = diff % 60;
    if (dd > 0) a3 = String("in ") + dd + (dd == 1 ? " Tag " : " Tagen ") + hh + " Std.";
    else if (hh > 0) a3 = String("in ") + hh + " Std. " + mm + " Min.";
    else a3 = String("in ") + mm + " Min.";
  } else {
    a2 = "Kein Wecker";
    a3 = "Antippen zum Einstellen";
  }
  setText(lbNA1, n1.c_str());
  setText(lbNA2, a2.c_str());
  setText(lbNA3, a3.c_str());
  // Nachtansicht
  setText(lbNAlarm, (alarmSnoozing() || (tv && alarmNext(when, idx))) ? (String(IC_BELL) + " " + a2).c_str() : "");
  setText(lbNRadio, rs.active ? (String(IC_MUSIC) + " Radio läuft").c_str() : "");
}

static void onAlarmCardSnoozeStop(lv_event_t*) {
  if (alarmSnoozing()) alarmStop();
}

static void uiTick(lv_timer_t*) {
  bool tv = timeValid();
  struct tm t = localTm(nowTime());
  RadioStatus rs = radioStatus();
  lv_obj_t* act = lv_scr_act();

  updateStart(t, tv, rs);
  if (curPage == 1 && act == scrMain) {
    if (builtStationsRev != stationsRev) rebuildStations();
    updateRadioPage(rs);
  }
  if (curPage == 3 && act == scrMain && !modal) {
    static uint32_t lastRefresh = 0;
    if (millis() - lastRefresh > 2000) {
      lastRefresh = millis();
      refreshSettings();
    }
  }

  // Dialoge
  if (modal && dlgKind == 6) refreshTempDialog();
  if (modal && dlgKind == 1) {
    if (dlgSensor) setText(dlgSensor, climateDiag());
    if (netScanState() == 2 && lastScanShown != 2) {
      lastScanShown = 2;
      fillWifiList();
    }
    int cs = netConnectState();
    int shown = cs * 10 + netConnectAttempt();
    if (shown != lastConnShown) {
      lastConnShown = shown;
      if (cs == 1 && netConnectAttempt() > 1)
        setTextFmt(dlgStatus, "Verbinde mit %s … (Versuch %d von 3)", cfg.s.wifiSsid.c_str(), netConnectAttempt());
      else if (cs == 1) setTextFmt(dlgStatus, "Verbinde mit %s …", cfg.s.wifiSsid.c_str());
      else if (cs == 3) setText(dlgStatus, netFailText().c_str());
      setColor(dlgStatus, cs == 3 ? 0xFFB454 : COL_MUTED);
    }
    if (netConnected())
      setTextFmt(dlgStatus, "Verbunden mit %s · Webseite: http://%s", netSsid().c_str(), netIp().c_str());
    else if (cs == 0)
      setText(dlgStatus, "Netzwerk antippen");
  }
  if (modal && dlgKind == 3) {
    int gs = geoState();
    if (gs != lastGeoShown) {
      lastGeoShown = gs;
      if (gs == 2) showCityResults();
      else if (gs == 3) setTextFmt(dlgStatus, "Suche fehlgeschlagen (Fehler %d)", geoError());
    }
  }

  // Update
  if (netUpdateRunning()) {
    showUpdateOverlay();
    setText(ovUpdLabel, netUpdateMessage().c_str());
    lv_bar_set_value(ovUpdBar, netUpdateProgress(), LV_ANIM_OFF);
  } else if (ovUpdate) {
    lv_obj_del(ovUpdate);
    ovUpdate = nullptr;
  }

  // Bildschirmwechsel und Helligkeit
  uint32_t idle = displayIdleMs();
  bool night = tv && inNightWindow(t);
  uint8_t target;
  if (alarmRinging()) {
    if (act != scrRing) {
      if (modal) closeModal();
      prepareRing();
      lv_scr_load(scrRing);
    }
    target = cfg.s.brightness < 60 ? 60 : cfg.s.brightness;
  } else {
    if (act == scrRing) setPage(0);
    act = lv_scr_act();
    if (night && act != scrNight && !netUpdateRunning()) {
      uint32_t limit = (act == scrEdit || modal) ? 90000 : 20000;
      if (idle > limit) {
        if (modal) closeModal();
        lv_scr_load(scrNight);
      }
    }
    if (!night && act == scrNight) setPage(0);
    if (!night && idle > 120000 && act == scrMain && curPage != 0 && !modal) setPage(0);
    uint16_t offMin = DISPLAY_OFF_MIN[night ? cfg.s.displayOffNight : cfg.s.displayOff];
    bool off = offMin && idle > (uint32_t)offMin * 60000UL && !netUpdateRunning();
    target = off ? 0 : (night ? cfg.s.nightBrightness : cfg.s.brightness);
  }
  if (lv_scr_act() == scrNight) {
    bigClockColor(clkNight, NIGHT_COLORS[cfg.s.clockColor]);
    bigClockColor(clkNightBig, NIGHT_COLORS[cfg.s.clockColor]);
  }
  displaySetTarget(target);
}

// ---------------------------------------------------------------------------

void uiBegin() {
  lv_disp_t* d = lv_disp_get_default();
  lv_theme_t* th = lv_theme_default_init(d, C(COL_B2), C(COL_B3), true, &nw_font_14);
  lv_disp_set_theme(d, th);
  initStyles();

  scrMain = lv_obj_create(nullptr);
  lv_obj_add_style(scrMain, &sScreen, 0);
  lv_obj_clear_flag(scrMain, LV_OBJ_FLAG_SCROLLABLE);
  for (int i = 0; i < 4; i++) {
    pages[i] = box(scrMain, 0, 0, 480, 256);
  }
  buildStart(pages[0]);
  buildRadio(pages[1]);
  buildAlarmsPage(pages[2]);
  buildSettings(pages[3]);
  buildNav(scrMain);
  buildEdit();
  buildRing();
  buildNight();

  // Schlummern direkt auf der Startseite beenden
  lv_obj_t* alarmCard = lv_obj_get_parent(lbNA1);
  lv_obj_add_event_cb(alarmCard, onAlarmCardSnoozeStop, LV_EVENT_LONG_PRESSED, nullptr);

  updateClockColor();
  refreshSettings();
  setPage(0);
  lv_scr_load(scrMain);
  lv_timer_create(uiTick, 250, nullptr);
  uiTick(nullptr);

  if (cfg.s.wifiSsid.isEmpty()) {
    setPage(3);
    openWifiDialog();
  }
}
