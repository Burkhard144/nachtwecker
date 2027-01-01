#include "app.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

Config cfg;
volatile uint32_t stationsRev = 1;

const uint32_t CLOCK_COLORS[6] = {0x9AD4FF, 0xFFFFFF, 0xFFC46B, 0xFF6B5E, 0xB79CFF, 0x6FE3FF};
const char* const CLOCK_COLOR_NAMES[6] = {"Hellblau", "Weiß", "Bernstein", "Rot", "Violett", "Türkis"};
const uint16_t DISPLAY_OFF_MIN[4] = {0, 1, 5, 15};

const char* const WEEKDAY_LONG[7] = {"Sonntag", "Montag", "Dienstag", "Mittwoch",
                                     "Donnerstag", "Freitag", "Samstag"};
const char* const WEEKDAY_SHORT[7] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
const char* const MONTH_LONG[12] = {"Januar", "Februar", "März", "April", "Mai", "Juni",
                                    "Juli", "August", "September", "Oktober", "November", "Dezember"};
const char* const MONTH_SHORT[12] = {"Jan.", "Feb.", "März", "Apr.", "Mai", "Juni",
                                     "Juli", "Aug.", "Sept.", "Okt.", "Nov.", "Dez."};

static const char* CONFIG_FILE = "/config.json";
static uint32_t saveDueAt = 0;

static void setDefaults() {
  cfg.s = Settings();
  cfg.s.updateUrl = NW_UPDATE_URL;
  cfg.stations.clear();
  // Burkhards Sender. Die Stream-Adresse wird beim ersten Abspielen
  // im Senderverzeichnis gesucht und dann gespeichert.
  cfg.stations.push_back({"Absolut Classics", "absolut oldie classics", "", true});
  cfg.stations.push_back({"Oldie Antenne", "OLDIE ANTENNE", "", true});
  cfg.stations.push_back({"Antenne NRW", "ANTENNE NRW", "", false});
  cfg.stations.push_back({"80s80s", "80s80s", "", false});
  cfg.alarms.clear();
  Alarm a;
  a.enabled = false;
  a.hour = 6;
  a.minute = 30;
  a.days = 0x1F;
  a.station = 0;
  a.volume = 50;
  cfg.alarms.push_back(a);
}

void configBegin() {
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS konnte nicht gestartet werden");
  }
  setDefaults();
  File f = LittleFS.open(CONFIG_FILE, "r");
  if (!f) {
    Serial.println("Keine Einstellungen gefunden, nehme Standardwerte");
    configSaveNow();
    return;
  }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) {
    Serial.printf("Einstellungen fehlerhaft (%s), nehme Standardwerte\n", err.c_str());
    return;
  }
  JsonObject s = doc["s"];
  Settings& d = cfg.s;
  d.brightness = s["brightness"] | d.brightness;
  d.clockColor = s["clockColor"] | d.clockColor;
  if (d.clockColor > 5) d.clockColor = 0;
  d.nightEnabled = s["nightEnabled"] | d.nightEnabled;
  d.nightFrom = s["nightFrom"] | d.nightFrom;
  d.nightTo = s["nightTo"] | d.nightTo;
  d.nightBrightness = s["nightBrightness"] | d.nightBrightness;
  d.displayOff = s["displayOff"] | d.displayOff;
  if (d.displayOff > 3) d.displayOff = 0;
  d.displayOffNight = s["displayOffNight"] | d.displayOffNight;
  if (d.displayOffNight > 3) d.displayOffNight = 0;
  d.tempOffset10 = s["tempOffset10"] | d.tempOffset10;
  if (d.tempOffset10 < -100 || d.tempOffset10 > 100) d.tempOffset10 = -30;
  d.city = s["city"] | "";
  d.lat = s["lat"].isNull() ? NAN : s["lat"].as<float>();
  d.lon = s["lon"].isNull() ? NAN : s["lon"].as<float>();
  d.volume = s["volume"] | d.volume;
  d.lastStation = s["lastStation"] | d.lastStation;
  d.snooze = s["snooze"] | d.snooze;
  d.rotate180 = s["rotate180"] | d.rotate180;
  d.wifiSsid = s["wifiSsid"] | "";
  d.wifiPass = s["wifiPass"] | "";
  d.wifiLowTx = s["wifiLowTx"] | false;
  d.updateUrl = s["updateUrl"] | "";
  if (d.updateUrl.isEmpty()) d.updateUrl = NW_UPDATE_URL;

  JsonArray st = doc["stations"];
  if (!st.isNull() && st.size() > 0) {
    cfg.stations.clear();
    for (JsonObject o : st) {
      if (cfg.stations.size() >= MAX_STATIONS) break;
      Station x;
      x.name = o["name"] | "";
      x.search = o["search"] | "";
      x.url = o["url"] | "";
      x.fav = o["fav"] | false;
      if (x.name.length()) cfg.stations.push_back(x);
    }
  }
  JsonArray al = doc["alarms"];
  if (!al.isNull()) {
    cfg.alarms.clear();
    for (JsonObject o : al) {
      if (cfg.alarms.size() >= MAX_ALARMS) break;
      Alarm a;
      a.enabled = o["enabled"] | a.enabled;
      a.hour = o["hour"] | a.hour;
      a.minute = o["minute"] | a.minute;
      a.once = o["once"] | a.once;
      a.days = o["days"] | a.days;
      a.onceDay = o["onceDay"] | 0;
      a.station = o["station"] | 0;
      a.volume = o["volume"] | a.volume;
      cfg.alarms.push_back(a);
    }
  }
  if (cfg.s.lastStation >= (int)cfg.stations.size()) cfg.s.lastStation = 0;
  Serial.printf("Einstellungen geladen: %u Sender, %u Wecker\n", cfg.stations.size(), cfg.alarms.size());
}

void configSave() { saveDueAt = millis() + 2000; if (saveDueAt == 0) saveDueAt = 1; }

void configSaveNow() {
  saveDueAt = 0;
  JsonDocument doc;
  JsonObject s = doc["s"].to<JsonObject>();
  const Settings& d = cfg.s;
  s["brightness"] = d.brightness;
  s["clockColor"] = d.clockColor;
  s["nightEnabled"] = d.nightEnabled;
  s["nightFrom"] = d.nightFrom;
  s["nightTo"] = d.nightTo;
  s["nightBrightness"] = d.nightBrightness;
  s["displayOff"] = d.displayOff;
  s["displayOffNight"] = d.displayOffNight;
  s["tempOffset10"] = d.tempOffset10;
  s["city"] = d.city;
  if (!isnan(d.lat)) s["lat"] = d.lat;
  if (!isnan(d.lon)) s["lon"] = d.lon;
  s["volume"] = d.volume;
  s["lastStation"] = d.lastStation;
  s["snooze"] = d.snooze;
  s["rotate180"] = d.rotate180;
  s["wifiSsid"] = d.wifiSsid;
  s["wifiPass"] = d.wifiPass;
  s["wifiLowTx"] = d.wifiLowTx;
  s["updateUrl"] = d.updateUrl;
  JsonArray st = doc["stations"].to<JsonArray>();
  for (auto& x : cfg.stations) {
    JsonObject o = st.add<JsonObject>();
    o["name"] = x.name;
    o["search"] = x.search;
    o["url"] = x.url;
    o["fav"] = x.fav;
  }
  JsonArray al = doc["alarms"].to<JsonArray>();
  for (auto& a : cfg.alarms) {
    JsonObject o = al.add<JsonObject>();
    o["enabled"] = a.enabled;
    o["hour"] = a.hour;
    o["minute"] = a.minute;
    o["once"] = a.once;
    o["days"] = a.days;
    o["onceDay"] = a.onceDay;
    o["station"] = a.station;
    o["volume"] = a.volume;
  }
  File f = LittleFS.open("/config.tmp", "w");
  if (!f) {
    Serial.println("Einstellungen konnten nicht gespeichert werden");
    return;
  }
  serializeJson(doc, f);
  f.close();
  LittleFS.remove(CONFIG_FILE);
  LittleFS.rename("/config.tmp", CONFIG_FILE);
}

void configLoop() {
  if (saveDueAt && (int32_t)(millis() - saveDueAt) >= 0) configSaveNow();
}

String stationsToJson() {
  JsonDocument doc;
  JsonArray st = doc.to<JsonArray>();
  for (auto& x : cfg.stations) {
    JsonObject o = st.add<JsonObject>();
    o["name"] = x.name;
    o["search"] = x.search;
    o["url"] = x.url;
    o["fav"] = x.fav;
  }
  String out;
  serializeJson(doc, out);
  return out;
}

bool stationsFromJson(const String& json) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  JsonArray st = doc.as<JsonArray>();
  if (st.isNull()) return false;
  std::vector<Station> list;
  for (JsonObject o : st) {
    if (list.size() >= MAX_STATIONS) break;
    Station x;
    x.name = o["name"] | "";
    x.name.trim();
    x.search = o["search"] | "";
    x.url = o["url"] | "";
    x.url.trim();
    x.fav = o["fav"] | false;
    if (x.name.length() == 0) continue;
    if (x.search.length() == 0) x.search = x.name;
    list.push_back(x);
  }
  if (list.empty()) return false;
  cfg.stations = list;
  stationsRev++;
  if (cfg.s.lastStation >= (int)cfg.stations.size()) cfg.s.lastStation = 0;
  for (auto& a : cfg.alarms)
    if (a.station >= (int)cfg.stations.size()) a.station = 0;
  configSave();
  return true;
}

// ---------------- Zeit ----------------

bool timeValid() {
  time_t t = time(nullptr);
  return t > 1735689600;  // nach dem 1.1.2025
}

time_t nowTime() { return time(nullptr); }

struct tm localTm(time_t t) {
  struct tm r;
  localtime_r(&t, &r);
  return r;
}

int32_t dayNumber(time_t t) {
  struct tm r = localTm(t);
  // Kalendertag unabhaengig von der Sommerzeit berechnen
  int y = r.tm_year + 1900;
  int m = r.tm_mon + 1;
  int d = r.tm_mday;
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
  int m = minutesOfDay(t);
  int a = cfg.s.nightFrom, b = cfg.s.nightTo;
  if (a == b) return false;
  if (a < b) return m >= a && m < b;
  return m >= a || m < b;  // ueber Mitternacht
}

int weekdayMon0(const struct tm& t) { return (t.tm_wday + 6) % 7; }
