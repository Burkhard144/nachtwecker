// Ersatzfunktionen fuer die PC-Vorschau
#include "Arduino.h"
#include "../src/app.h"
#include "../src/radio.h"
#include "../src/alarms.h"
#include "../src/weather.h"
#include "../src/net.h"
#include "../src/display.h"
#include <time.h>
#include <stdlib.h>

static uint32_t simMs = 0;
extern "C" uint32_t millis(void) { return simMs; }
void simAdvance(uint32_t ms) { simMs += ms; }

Config cfg;
volatile uint32_t stationsRev = 1;
const uint32_t CLOCK_COLORS[6] = {0x9AD4FF, 0xFFFFFF, 0xFFC46B, 0xFF6B5E, 0xB79CFF, 0x6FE3FF};
const char* const CLOCK_COLOR_NAMES[6] = {"Hellblau", "Weiß", "Bernstein", "Rot", "Violett", "Türkis"};
const uint16_t DISPLAY_OFF_MIN[4] = {0, 1, 5, 15};
const char* const WEEKDAY_LONG[7] = {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"};
const char* const WEEKDAY_SHORT[7] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
const char* const MONTH_LONG[12] = {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"};
const char* const MONTH_SHORT[12] = {"Jan.", "Feb.", "März", "Apr.", "Mai", "Juni", "Juli", "Aug.", "Sept.", "Okt.", "Nov.", "Dez."};

time_t simNow = 0;
void configBegin() {}
void configSave() {}
void configSaveNow() {}
void configLoop() {}
String stationsToJson() { return "[]"; }
bool stationsFromJson(const String&) { return false; }
bool timeValid() { return true; }
time_t nowTime() { return simNow; }
struct tm localTm(time_t t) { struct tm r; localtime_r(&t, &r); return r; }
int32_t dayNumber(time_t t) {
  struct tm r = localTm(t);
  int y = r.tm_year + 1900, m = r.tm_mon + 1, d = r.tm_mday;
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int)doe - 719468;
}
int minutesOfDay(const struct tm& t) { return t.tm_hour * 60 + t.tm_min; }
bool inNightWindow(const struct tm& t) {
  if (!cfg.s.nightEnabled) return false;
  int m = minutesOfDay(t), a = cfg.s.nightFrom, b = cfg.s.nightTo;
  if (a < b) return m >= a && m < b;
  return m >= a || m < b;
}
int weekdayMon0(const struct tm& t) { return (t.tm_wday + 6) % 7; }

// Radio
RadioStatus simRadio;
void radioBegin() {}
void radioLoop() {}
void radioPlayStation(int) {}
void radioStop() {}
void radioSetVolume(uint8_t) {}
void radioPlayBeep() {}
RadioStatus radioStatus() { return simRadio; }
bool radioIsActive() { return simRadio.active; }
String radioSearchJson(const String&) { return "[]"; }

// Wecker
bool simRinging = false;
int simRingIdx = 0;
void alarmsLoop() {}
bool alarmRinging() { return simRinging; }
int alarmRingingIndex() { return simRingIdx; }
void alarmSnooze() {}
void alarmStop() {}
bool alarmSnoozing() { return false; }
time_t alarmSnoozeUntil() { return 0; }
time_t alarmNextOccurrence(const Alarm&, time_t) { return 0; }
bool alarmNext(time_t& when, int& idx) {
  struct tm t = localTm(simNow);
  t.tm_mday += 1; t.tm_hour = 6; t.tm_min = 30; t.tm_sec = 0; t.tm_isdst = -1;
  when = mktime(&t); idx = 0; return true;
}
int32_t alarmOnceDayFor(uint8_t h, uint8_t m) {
  struct tm t = localTm(simNow);
  int32_t today = dayNumber(simNow);
  return (h * 60 + m > t.tm_hour * 60 + t.tm_min) ? today : today + 1;
}
void alarmTest(int) {}

// Wetter
void weatherBegin() {}
void weatherRefresh() {}
WeatherData weatherGet() { WeatherData w; w.valid = true; w.temp = 3.2f; w.tmax = 7; w.tmin = 1; w.code = 3; w.isDay = false; return w; }
const char* weatherText(int) { return "Bewölkt"; }
const char* weatherIcon(int, bool) { return "\xEF\x83\x82"; }
void geoSearch(const String&) {}
int simGeo = 0;
int geoError() { return -1; }
int geoState() { return simGeo; }
std::vector<GeoResult> geoResults() {
  return {{"Köln", "Nordrhein-Westfalen · DE", 50.93f, 6.95f}, {"Köln-Porz", "Nordrhein-Westfalen · DE", 50.88f, 7.05f}};
}

// Netz
void netBegin() {}
void netLoop() {}
int simConn = 2;
bool netConnected() { return simConn == 2; }
String netSsid() { return "Heimnetz"; }
String netIp() { return "192.168.2.34"; }
void netConnect(const String&, const String&) {}
int netConnectState() { return simConn; }
int netConnectAttempt() { return 0; }
String netFailText() { return "Passwort wird abgelehnt · Code 15"; }
void netStartScan() {}
int netScanState() { return 2; }
std::vector<WifiNet> netScanResults() {
  return {{"Heimnetz", -48, true}, {"Speedport-Gast", -61, true}, {"Nachbar-WLAN", -72, true}, {"Telekom_FON", -80, false}};
}
bool netUpdateRunning() { return false; }
int netUpdateProgress() { return 0; }
String netUpdateMessage() { return ""; }
void netStartOnlineUpdate() {}

// Display
void displayBegin() {}
void displayLoop() {}
void displaySetTarget(uint8_t) {}
void displayWake() {}
uint32_t displayIdleMs() { return 0; }
bool displayTouchActive() { return false; }
void displaySetRotation180(bool) {}

// Raumsensor
bool climateOk() { return true; }
float climateTemp() { return 21.4f; }
float climateTempRaw() { return 24.4f; }
float climateHum() { return 45.0f; }
const char* climateDiag() { return "Raumsensor: 21,4 °C · 45 %"; }
