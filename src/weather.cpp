#include "weather.h"
#include "app.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>

static SemaphoreHandle_t mtx;
static WeatherData data;
static volatile bool refreshReq = true;
static volatile int gState = 0;
static String gQuery;
static std::vector<GeoResult> gResults;

static void lock() { xSemaphoreTake(mtx, portMAX_DELAY); }
static void unlock() { xSemaphoreGive(mtx); }

static String urlEncode(const String& s) {
  String out;
  const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += (char)c;
    else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 15];
    }
  }
  return out;
}

static bool httpsGet(const String& url, String& body) {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(10000);
  http.setConnectTimeout(8000);
  http.setUserAgent("Nachtwecker/" NW_VERSION);
  if (!http.begin(client, url)) return false;
  int code = http.GET();
  if (code != 200) {
    Serial.printf("HTTP %d bei %s\n", code, url.c_str());
    http.end();
    return false;
  }
  body = http.getString();
  http.end();
  return true;
}

static bool fetchWeather(float lat, float lon) {
  char url[300];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,weather_code,is_day"
           "&daily=temperature_2m_max,temperature_2m_min&timezone=Europe%%2FBerlin&forecast_days=1",
           lat, lon);
  String body;
  if (!httpsGet(url, body)) return false;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return false;
  WeatherData w;
  w.temp = doc["current"]["temperature_2m"] | 0.0f;
  w.code = doc["current"]["weather_code"] | 0;
  w.isDay = (doc["current"]["is_day"] | 1) == 1;
  w.tmax = doc["daily"]["temperature_2m_max"][0] | 0.0f;
  w.tmin = doc["daily"]["temperature_2m_min"][0] | 0.0f;
  w.valid = !doc["current"]["temperature_2m"].isNull();
  lock();
  data = w;
  unlock();
  return w.valid;
}

static void doGeo(const String& q) {
  String body;
  String url = "https://geocoding-api.open-meteo.com/v1/search?name=" + urlEncode(q) +
               "&count=6&language=de&format=json";
  std::vector<GeoResult> res;
  if (!httpsGet(url, body)) {
    gState = 3;
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, body)) {
    gState = 3;
    return;
  }
  for (JsonObject o : doc["results"].as<JsonArray>()) {
    GeoResult g;
    g.name = o["name"] | "";
    String a1 = o["admin1"] | "";
    String cc = o["country_code"] | "";
    g.region = a1.length() ? a1 + (cc.length() ? " · " + cc : "") : cc;
    g.lat = o["latitude"] | 0.0f;
    g.lon = o["longitude"] | 0.0f;
    if (g.name.length()) res.push_back(g);
  }
  lock();
  gResults = res;
  unlock();
  gState = 2;
}

static void weatherTask(void*) {
  uint32_t lastOk = 0, lastTry = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(500));
    if (WiFi.status() != WL_CONNECTED) continue;
    if (gState == 1) {
      String q;
      lock();
      q = gQuery;
      unlock();
      doGeo(q);
      continue;
    }
    uint32_t now = millis();
    bool due = refreshReq || (lastOk == 0 && now - lastTry > 30000) || (lastOk && now - lastOk > 15UL * 60 * 1000);
    if (!due) continue;
    float lat = cfg.s.lat, lon = cfg.s.lon;
    if (isnan(lat) || isnan(lon)) {
      refreshReq = false;
      continue;
    }
    refreshReq = false;
    lastTry = now;
    if (fetchWeather(lat, lon)) lastOk = millis();
  }
}

void weatherBegin() {
  mtx = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(weatherTask, "wetter", 10240, nullptr, 1, nullptr, 0);
}

void weatherRefresh() {
  if (mtx) {
    lock();
    data.valid = false;
    unlock();
  }
  refreshReq = true;
}

WeatherData weatherGet() {
  WeatherData w;
  if (!mtx) return w;
  lock();
  w = data;
  unlock();
  return w;
}

void geoSearch(const String& q) {
  lock();
  gQuery = q;
  gResults.clear();
  unlock();
  gState = 1;
}

int geoState() { return gState; }

std::vector<GeoResult> geoResults() {
  lock();
  auto r = gResults;
  unlock();
  return r;
}

const char* weatherText(int c) {
  switch (c) {
    case 0: return "Klar";
    case 1: return "Heiter";
    case 2: return "Wolkig";
    case 3: return "Bewölkt";
    case 45: case 48: return "Nebel";
    case 51: case 53: case 55: return "Nieselregen";
    case 56: case 57: return "Eisiger Niesel";
    case 61: return "Leichter Regen";
    case 63: return "Regen";
    case 65: return "Starker Regen";
    case 66: case 67: return "Eisregen";
    case 71: return "Leichter Schnee";
    case 73: return "Schnee";
    case 75: return "Starker Schnee";
    case 77: return "Schneegriesel";
    case 80: case 81: return "Schauer";
    case 82: return "Starke Schauer";
    case 85: case 86: return "Schneeschauer";
    case 95: return "Gewitter";
    case 96: case 99: return "Gewitter, Hagel";
    default: return "";
  }
}

// Symbole aus Font Awesome (in nw_icon_18/24/40 enthalten)
#define IC_SUN "\xEF\x86\x85"
#define IC_MOON "\xEF\x86\x86"
#define IC_CLOUD_SUN "\xEF\x9B\x84"
#define IC_CLOUD_MOON "\xEF\x9B\x83"
#define IC_CLOUD "\xEF\x83\x82"
#define IC_SMOG "\xEF\x9D\x9F"
#define IC_RAIN "\xEF\x9C\xBD"
#define IC_SHOWERS "\xEF\x9D\x80"
#define IC_SNOW "\xEF\x8B\x9C"
#define IC_BOLT "\xEF\x83\xA7"

const char* weatherIcon(int c, bool day) {
  switch (c) {
    case 0: return day ? IC_SUN : IC_MOON;
    case 1: case 2: return day ? IC_CLOUD_SUN : IC_CLOUD_MOON;
    case 3: return IC_CLOUD;
    case 45: case 48: return IC_SMOG;
    case 51: case 53: case 55: case 56: case 57: case 61: case 63: case 66: case 67: return IC_RAIN;
    case 65: case 80: case 81: case 82: return IC_SHOWERS;
    case 71: case 73: case 75: case 77: case 85: case 86: return IC_SNOW;
    case 95: case 96: case 99: return IC_BOLT;
    default: return IC_CLOUD;
  }
}
