#include "climate.h"
#include <Wire.h>

static const int PIN_SDA = 17;
static const int PIN_SCL = 18;
static const uint8_t AHT_ADDR = 0x38;

static TwoWire bus(1);  // eigener I2C-Bus, der Touch nutzt Bus 0
static bool present = false;
static int state = 0;   // 0 warten, 1 Messung laeuft
static uint32_t tNext = 0, tStart = 0, tLastOk = 0;
static float temp = NAN, hum = NAN;

static bool probe() {
  bus.beginTransmission(AHT_ADDR);
  if (bus.endTransmission() != 0) return false;
  // Kalibrierbit pruefen, sonst initialisieren
  bus.requestFrom(AHT_ADDR, (uint8_t)1);
  uint8_t st = bus.available() ? bus.read() : 0;
  if (!(st & 0x08)) {
    bus.beginTransmission(AHT_ADDR);
    bus.write(0xBE);
    bus.write(0x08);
    bus.write(0x00);
    bus.endTransmission();
    delay(10);
  }
  return true;
}

void climateBegin() {
  bus.begin(PIN_SDA, PIN_SCL, 100000);
  bus.setTimeOut(20);
  delay(40);  // Sensor braucht nach dem Einschalten etwas Zeit
  present = probe();
  Serial.printf("Raumsensor AHT20: %s\n", present ? "gefunden" : "nicht gefunden");
  tNext = millis() + 500;
}

void climateLoop() {
  uint32_t now = millis();
  if (state == 0) {
    if ((int32_t)(now - tNext) < 0) return;
    if (!present) {
      present = probe();            // Sensor nachtraeglich angesteckt?
      tNext = now + (present ? 200 : 60000);
      return;
    }
    bus.beginTransmission(AHT_ADDR);
    bus.write(0xAC);
    bus.write(0x33);
    bus.write(0x00);
    if (bus.endTransmission() != 0) {
      present = false;
      tNext = now + 60000;
      return;
    }
    tStart = now;
    state = 1;
    return;
  }
  // Messung dauert etwa 80 ms
  if (now - tStart < 90) return;
  state = 0;
  tNext = now + 30000;  // alle 30 Sekunden messen
  uint8_t d[7] = {0};
  if (bus.requestFrom(AHT_ADDR, (uint8_t)7) != 7) {
    present = false;
    tNext = now + 60000;
    return;
  }
  for (int i = 0; i < 7; i++) d[i] = bus.read();
  if (d[0] & 0x80) {  // noch beschaeftigt: gleich nochmal
    tNext = now + 200;
    return;
  }
  uint32_t rh = ((uint32_t)d[1] << 12) | ((uint32_t)d[2] << 4) | (d[3] >> 4);
  uint32_t rt = (((uint32_t)d[3] & 0x0F) << 16) | ((uint32_t)d[4] << 8) | d[5];
  float h = rh * 100.0f / 1048576.0f;
  float t = rt * 200.0f / 1048576.0f - 50.0f;
  if (t < -40 || t > 85 || h < 0 || h > 100) return;
  // leicht glaetten, damit die Anzeige nicht springt
  if (isnan(temp)) {
    temp = t;
    hum = h;
  } else {
    temp = temp * 0.7f + t * 0.3f;
    hum = hum * 0.7f + h * 0.3f;
  }
  tLastOk = now;
}

bool climateOk() { return present && !isnan(temp) && millis() - tLastOk < 180000; }
float climateTemp() { return temp; }
float climateHum() { return hum; }
