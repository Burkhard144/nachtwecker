#include "climate.h"
#include <Wire.h>

static const uint8_t AHT_ADDR = 0x38;

static TwoWire& bus = Wire1;  // zweiter I2C-Bus, der Touch nutzt Wire (Bus 0)
static int pinSda = 17, pinScl = 18;
static bool present = false;
static int state = 0;   // 0 warten, 1 Messung laeuft
static uint32_t tNext = 0, tStart = 0, tLastOk = 0;
static float temp = NAN, hum = NAN;
static int fails = 0;
static char diag[96] = "Raumsensor: wird gesucht …";

static void startBus(int sda, int scl) {
  bus.end();
  bus.begin(sda, scl, 100000);
  bus.setTimeOut(30);
  pinSda = sda;
  pinScl = scl;
}

static bool ack(uint8_t addr) {
  bus.beginTransmission(addr);
  return bus.endTransmission() == 0;
}

// Prueft eine Leitung ohne I2C: haengt dort ein Sensor mit Strom (Pull-up),
// ist die Leitung offen oder liegt sie auf Masse?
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

// Sucht den AHT20; probiert beide Belegungen von IO17/IO18
static bool findSensor() {
  bus.end();
  const char* s17 = lineState(17);
  const char* s18 = lineState(18);
  const int pins[2][2] = {{17, 18}, {18, 17}};
  int other = -1;
  for (auto& p : pins) {
    startBus(p[0], p[1]);
    delay(5);
    if (ack(AHT_ADDR)) {
      // Kalibrierung pruefen, sonst initialisieren
      bus.requestFrom(AHT_ADDR, (uint8_t)1);
      uint8_t st = bus.available() ? bus.read() : 0;
      if ((st & 0x08) == 0) {
        bus.beginTransmission(AHT_ADDR);
        bus.write(0xBE);
        bus.write(0x08);
        bus.write(0x00);
        bus.endTransmission();
        delay(10);
      }
      snprintf(diag, sizeof(diag), "Raumsensor: gefunden (SDA IO%d, SCL IO%d)", pinSda, pinScl);
      Serial.println(diag);
      return true;
    }
    if (other < 0)
      for (uint8_t a = 0x08; a < 0x78; a++)
        if (ack(a)) {
          other = a;
          break;
        }
  }
  startBus(17, 18);
  if (other >= 0)
    snprintf(diag, sizeof(diag), "Raumsensor: Gerät 0x%02X gefunden, aber kein AHT20", other);
  else
    snprintf(diag, sizeof(diag), "Raumsensor: keine Antwort · IO17 %s · IO18 %s", s17, s18);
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
    bus.beginTransmission(AHT_ADDR);
    bus.write(0xAC);
    bus.write(0x33);
    bus.write(0x00);
    if (bus.endTransmission() != 0) {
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
  if (bus.requestFrom(AHT_ADDR, (uint8_t)7) != 7) {
    if (++fails >= 3) present = false;
    snprintf(diag, sizeof(diag), "Raumsensor: Messung fehlgeschlagen");
    tNext = now + 5000;
    return;
  }
  for (int i = 0; i < 7; i++) d[i] = bus.read();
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
  snprintf(diag, sizeof(diag), "Raumsensor: %.1f °C · %d %%", temp, (int)lroundf(hum));
  for (char* p = diag; *p; p++)
    if (*p == '.') *p = ',';
}

bool climateOk() { return present && !isnan(temp) && millis() - tLastOk < 180000; }
float climateTemp() { return temp; }
float climateHum() { return hum; }
const char* climateDiag() { return diag; }
