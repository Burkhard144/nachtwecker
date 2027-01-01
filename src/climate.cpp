#include "climate.h"
#include <Wire.h>
#include "app.h"

static const uint8_t AHT_ADDR = 0x38;

static TwoWire& bus = Wire1;  // zweiter I2C-Bus, der Touch nutzt Wire (Bus 0)
static int pinSda = 17, pinScl = 18;
static bool useSoft = false;  // true: Sensor wird direkt ueber die Pins angesprochen
static bool present = false;
static int state = 0;  // 0 warten, 1 Messung laeuft
static uint32_t tNext = 0, tStart = 0, tLastOk = 0;
static float temp = NAN, hum = NAN;
static int fails = 0;
static char diag[112] = "Raumsensor: wird gesucht …";

// ---------------- I2C direkt ueber die Pins (ohne Treiber) ----------------
static inline void dly() { delayMicroseconds(6); }
static inline void lineLow(int p) {
  digitalWrite(p, LOW);
  pinMode(p, OUTPUT);
}
static inline void lineRel(int p) { pinMode(p, INPUT_PULLUP); }
static void sclRel() {
  lineRel(pinScl);
  uint32_t t = micros();
  while (!digitalRead(pinScl) && micros() - t < 2000) {}  // Sensor darf den Takt halten
}
static void swStart() {
  lineRel(pinSda);
  sclRel();
  dly();
  lineLow(pinSda);
  dly();
  lineLow(pinScl);
  dly();
}
static void swStop() {
  lineLow(pinSda);
  dly();
  sclRel();
  dly();
  lineRel(pinSda);
  dly();
}
static bool swWrite(uint8_t b) {
  for (int i = 7; i >= 0; i--) {
    if (b & (1 << i)) lineRel(pinSda);
    else lineLow(pinSda);
    dly();
    sclRel();
    dly();
    lineLow(pinScl);
  }
  lineRel(pinSda);
  dly();
  sclRel();
  dly();
  bool ack = !digitalRead(pinSda);
  lineLow(pinScl);
  dly();
  return ack;
}
static uint8_t swRead(bool ack) {
  uint8_t b = 0;
  lineRel(pinSda);
  for (int i = 0; i < 8; i++) {
    dly();
    sclRel();
    dly();
    b = (b << 1) | (digitalRead(pinSda) ? 1 : 0);
    lineLow(pinScl);
  }
  if (ack) lineLow(pinSda);
  else lineRel(pinSda);
  dly();
  sclRel();
  dly();
  lineLow(pinScl);
  lineRel(pinSda);
  dly();
  return b;
}

// ---------------- gemeinsame Zugriffe ----------------
static bool devWrite(const uint8_t* d, int n) {
  if (useSoft) {
    swStart();
    bool ok = swWrite(AHT_ADDR << 1);
    for (int i = 0; ok && i < n; i++) ok = swWrite(d[i]);
    swStop();
    return ok;
  }
  bus.beginTransmission(AHT_ADDR);
  bus.write(d, n);
  return bus.endTransmission() == 0;
}
static bool devRead(uint8_t* d, int n) {
  if (useSoft) {
    swStart();
    bool ok = swWrite((AHT_ADDR << 1) | 1);
    if (ok)
      for (int i = 0; i < n; i++) d[i] = swRead(i < n - 1);
    swStop();
    return ok;
  }
  if (bus.requestFrom(AHT_ADDR, (uint8_t)n) != n) return false;
  for (int i = 0; i < n; i++) d[i] = bus.read();
  return true;
}

// Prueft eine Leitung: Sensor mit Strom (Pull-up), offen oder auf Masse?
static const char* lineState(int pin) {
  pinMode(pin, INPUT_PULLDOWN);
  delay(2);
  bool pd = digitalRead(pin);
  pinMode(pin, INPUT_PULLUP);
  delay(2);
  bool pu = digitalRead(pin);
  pinMode(pin, INPUT);
  if (pd) return "Spannung da";
  if (pu) return "offen";
  return "auf Masse";
}

static void initSensor() {
  uint8_t st = 0;
  devRead(&st, 1);
  if ((st & 0x08) == 0) {
    const uint8_t cmd[3] = {0xBE, 0x08, 0x00};
    devWrite(cmd, 3);
    delay(10);
  }
}

// Sucht den AHT20: erst ueber den I2C-Treiber, dann direkt ueber die Pins,
// jeweils in beiden Belegungen von IO17/IO18.
static bool findSensor() {
  const int pins[2][2] = {{17, 18}, {18, 17}};
  bus.end();
  const char* s17 = lineState(17);
  const char* s18 = lineState(18);
  int hw[2] = {-1, -1};
  for (int k = 0; k < 2; k++) {
    useSoft = false;
    pinSda = pins[k][0];
    pinScl = pins[k][1];
    if (!bus.begin(pinSda, pinScl, 100000)) {
      hw[k] = 99;
      continue;
    }
    bus.setTimeOut(50);
    delay(5);
    uint8_t st;
    bus.beginTransmission(AHT_ADDR);
    hw[k] = bus.endTransmission();
    if (hw[k] == 0 || devRead(&st, 1)) {  // Antwort ueber den Treiber
      initSensor();
      snprintf(diag, sizeof(diag), "Raumsensor: gefunden (SDA IO%d, SCL IO%d)", pinSda, pinScl);
      Serial.println(diag);
      return true;
    }
    bus.end();
  }
  for (int k = 0; k < 2; k++) {
    useSoft = true;
    pinSda = pins[k][0];
    pinScl = pins[k][1];
    lineRel(pinSda);
    lineRel(pinScl);
    delay(2);
    uint8_t st;
    if (devRead(&st, 1)) {
      initSensor();
      snprintf(diag, sizeof(diag), "Raumsensor: gefunden direkt (SDA IO%d, SCL IO%d)", pinSda, pinScl);
      Serial.println(diag);
      return true;
    }
  }
  useSoft = false;
  snprintf(diag, sizeof(diag), "Raumsensor: keine Antwort · IO17 %s · IO18 %s · Code %d/%d/D", s17, s18, hw[0], hw[1]);
  Serial.println(diag);
  return false;
}

void climateBegin() {
  delay(100);  // Sensor braucht nach dem Einschalten etwas Zeit
  present = findSensor();
  tNext = millis() + 300;
}

void climateLoop() {
  uint32_t now = millis();
  if (state == 0) {
    if ((int32_t)(now - tNext) < 0) return;
    if (!present) {
      present = findSensor();  // Sensor nachtraeglich angesteckt?
      tNext = now + (present ? 300 : 30000);
      return;
    }
    const uint8_t cmd[3] = {0xAC, 0x33, 0x00};
    if (!devWrite(cmd, 3)) {
      if (++fails >= 3) present = false;
      snprintf(diag, sizeof(diag), "Raumsensor: antwortet nicht mehr");
      tNext = now + 5000;
      return;
    }
    tStart = now;
    state = 1;
    return;
  }
  if (now - tStart < 100) return;  // Messung dauert etwa 80 ms
  state = 0;
  tNext = now + 30000;  // alle 30 Sekunden messen
  uint8_t d[7] = {0};
  if (!devRead(d, 7)) {
    if (++fails >= 3) present = false;
    snprintf(diag, sizeof(diag), "Raumsensor: Messung fehlgeschlagen");
    tNext = now + 5000;
    return;
  }
  if (d[0] & 0x80) {  // noch beschaeftigt: gleich nochmal
    tNext = now + 300;
    return;
  }
  uint32_t rh = ((uint32_t)d[1] << 12) | ((uint32_t)d[2] << 4) | (d[3] >> 4);
  uint32_t rt = (((uint32_t)d[3] & 0x0F) << 16) | ((uint32_t)d[4] << 8) | d[5];
  float h = rh * 100.0f / 1048576.0f;
  float t = rt * 200.0f / 1048576.0f - 50.0f;
  if (t < -40 || t > 85 || h < 0 || h > 100) {
    snprintf(diag, sizeof(diag), "Raumsensor: unplausibler Messwert");
    return;
  }
  fails = 0;
  if (isnan(temp)) {
    temp = t;
    hum = h;
  } else {  // leicht glaetten, damit die Anzeige nicht springt
    temp = temp * 0.7f + t * 0.3f;
    hum = hum * 0.7f + h * 0.3f;
  }
  tLastOk = now;
  snprintf(diag, sizeof(diag), "Raumsensor: %.1f °C · %d %% (gemessen %.1f °C)%s", climateTemp(), (int)lroundf(climateHum()), temp,
           useSoft ? " direkt" : "");
  for (char* p = diag; *p; p++)
    if (*p == '.') *p = ',';
}

bool climateOk() { return present && !isnan(temp) && millis() - tLastOk < 180000; }
float climateTempRaw() { return temp; }
float climateTemp() { return temp + cfg.s.tempOffset10 / 10.0f; }

// Saettigungsdampfdruck (Magnus-Formel), hPa
static float satVap(float t) { return 6.112f * expf(17.62f * t / (243.12f + t)); }

// Die gemessene Feuchte gilt fuer die (zu warme) Sensortemperatur. Fuer die
// korrigierte Temperatur wird sie ueber den Wasserdampfgehalt umgerechnet.
float climateHum() {
  if (isnan(hum)) return hum;
  float e = hum / 100.0f * satVap(temp);
  float rh = 100.0f * e / satVap(climateTemp());
  return rh > 100 ? 100 : rh;
}
const char* climateDiag() { return diag; }
