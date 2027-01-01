#include "net.h"
#include "app.h"
#include "radio.h"
#include "display.h"
#include "web_page.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <HTTPUpdate.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
#include "webget.h"
#include "climate.h"

static WebServer server(80);
static bool serverStarted = false;
static bool mdnsStarted = false;
static int connState = 0;
static int scanState = 0;
static std::vector<WifiNet> scanList;

static volatile bool updRunning = false;
static volatile int updProgress = 0;
static String updMsg;
static bool onlineUpdateReq = false;

bool netConnected() { return WiFi.status() == WL_CONNECTED; }
String netSsid() { return WiFi.SSID(); }
String netIp() { return netConnected() ? WiFi.localIP().toString() : String(""); }
int netConnectState() { return connState; }
bool netUpdateRunning() { return updRunning; }
int netUpdateProgress() { return updProgress; }
String netUpdateMessage() { return updMsg; }

// ---------------- Verbinden mit Wiederholung und Fehlerauswertung ----------------
static int attempt = 0;                  // 1..3
static uint32_t attemptStart = 0;
static volatile bool failSeen = false;   // Trennung waehrend des Versuchs
static volatile uint32_t failAt = 0;
static volatile uint8_t lastReason = 0;  // letzter Trennungsgrund vom WLAN-Treiber
static volatile bool staAssoc = false;   // mit Router verbunden (evtl. noch ohne IP)
static int failCode = 0;
static bool attemptLowTx = false;
static uint32_t lastAutoRetry = 0;
static uint32_t lostSince = 0;

static void onWifiEvent(arduino_event_id_t ev, arduino_event_info_t info) {
  if (ev == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    uint8_t r = info.wifi_sta_disconnected.reason;
    staAssoc = false;
    if (r == WIFI_REASON_ASSOC_LEAVE) return;  // selbst getrennt
    lastReason = r ? r : 1;
    failSeen = true;
    failAt = millis();
  } else if (ev == ARDUINO_EVENT_WIFI_STA_CONNECTED) {
    staAssoc = true;
  }
}

static void startAttempt(int n) {
  attempt = n;
  attemptStart = millis();
  failSeen = false;
  lastReason = 0;
  attemptLowTx = cfg.s.wifiLowTx || n == 3;  // dritter Versuch mit weniger Sendeleistung
  WiFi.setAutoReconnect(false);              // Wiederholungen steuern wir selbst
  WiFi.disconnect();
  delay(100);
  WiFi.begin(cfg.s.wifiSsid.c_str(), cfg.s.wifiPass.c_str(), 0, nullptr, false);
  WiFi.setTxPower(attemptLowTx ? WIFI_POWER_11dBm : WIFI_POWER_19_5dBm);
  wifi_config_t c;
  if (esp_wifi_get_config(WIFI_IF_STA, &c) == ESP_OK) {
    c.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;  // WPA3 beider Varianten zulassen
    c.sta.failure_retry_cnt = 2;
    esp_wifi_set_config(WIFI_IF_STA, &c);
  }
  esp_wifi_connect();
  connState = 1;
}

int netConnectAttempt() { return attempt; }

String netFailText() {
  const char* t;
  switch (failCode) {
    case 14: case 15: case 202: case 204:
      t = "Passwort wird abgelehnt"; break;
    case 201:
      t = "Netz nicht erreichbar (nur 2,4 GHz)"; break;
    case 18: case 19: case 20: case 21: case 22: case 24: case 210: case 211:
      t = "Verschlüsselung passt nicht"; break;
    case 2: case 4: case 200: case 203: case 205: case 212:
      t = "Kein stabiler Kontakt zum Router"; break;
    case 3: case 5: case 6: case 7: case 9:
      t = "Router lehnt das Gerät ab"; break;
    case 250:
      t = "Router gibt keine IP-Adresse"; break;
    default:
      t = "Verbindung fehlgeschlagen"; break;
  }
  return String(t) + " · Code " + String(failCode);
}

void netConnect(const String& ssid, const String& pass) {
  cfg.s.wifiSsid = ssid;
  cfg.s.wifiPass = pass;
  configSaveNow();
  lastAutoRetry = millis();
  startAttempt(1);
}

static void pollConnect() {
  if (connState == 1) {
    if (WiFi.status() == WL_CONNECTED) {
      connState = 2;
      attempt = 0;
      lostSince = 0;
      WiFi.setAutoReconnect(true);
      if (attemptLowTx != cfg.s.wifiLowTx) {  // Einstellung merken, die funktioniert hat
        cfg.s.wifiLowTx = attemptLowTx;
        configSave();
      }
      return;
    }
    uint32_t el = millis() - attemptStart;
    bool failed = (failSeen && millis() - failAt > 2500) || el > 15000;
    if (failed && !(staAssoc && el < 15000)) {
      int code = lastReason;
      if (!code && staAssoc) code = 250;  // verbunden, aber keine IP
      if (attempt < 3) {
        startAttempt(attempt + 1);
      } else {
        failCode = code;
        connState = 3;
        attempt = 0;
        lastAutoRetry = millis();
        WiFi.setAutoReconnect(true);
      }
    }
    return;
  }
  if (!cfg.s.wifiSsid.length()) return;
  // Im Hintergrund weiter versuchen (Router war aus, Verbindung verloren …)
  if (connState == 3 && millis() - lastAutoRetry > 120000) {
    lastAutoRetry = millis();
    startAttempt(1);
  } else if (connState == 2 && WiFi.status() != WL_CONNECTED) {
    if (!lostSince) lostSince = millis();
    if (millis() - lostSince > 60000) {
      lostSince = 0;
      startAttempt(1);
    }
  } else if (connState == 2) {
    lostSince = 0;
  }
}

void netStartScan() {
  scanList.clear();
  WiFi.scanDelete();
  if (WiFi.scanNetworks(true, false) == WIFI_SCAN_FAILED) {
    scanState = 2;
    return;
  }
  scanState = 1;
}

int netScanState() { return scanState; }
std::vector<WifiNet> netScanResults() { return scanList; }

static void pollScan() {
  if (scanState != 1) return;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return;
  scanList.clear();
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (s.isEmpty()) continue;
    bool dup = false;
    for (auto& w : scanList)
      if (w.ssid == s) {
        dup = true;
        if (WiFi.RSSI(i) > w.rssi) w.rssi = WiFi.RSSI(i);
      }
    if (dup) continue;
    scanList.push_back({s, WiFi.RSSI(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN});
  }
  std::sort(scanList.begin(), scanList.end(), [](const WifiNet& a, const WifiNet& b) { return a.rssi > b.rssi; });
  WiFi.scanDelete();
  scanState = 2;
}

// ---------------- Webseite ----------------

static void sendJson(int code, const String& s) { server.send(code, "application/json", s); }

static void handleStatus() {
  JsonDocument d;
  d["version"] = NW_VERSION;
  char buf[32] = "--";
  if (timeValid()) {
    struct tm t = localTm(nowTime());
    strftime(buf, sizeof(buf), "%d.%m.%Y %H:%M", &t);
  }
  d["time"] = buf;
  d["ssid"] = WiFi.SSID();
  d["ip"] = WiFi.localIP().toString();
  d["rssi"] = WiFi.RSSI();
  d["rotate180"] = cfg.s.rotate180;
  d["updateUrl"] = cfg.s.updateUrl;
  d["heap"] = ESP.getFreeHeap();
  d["heapInternal"] = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  d["heapBlock"] = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
  d["roomSensor"] = climateDiag();
  if (climateOk()) {
    d["roomTemp"] = roundf(climateTemp() * 10) / 10;
    d["roomHum"] = roundf(climateHum());
    d["roomTempMeasured"] = roundf(climateTempRaw() * 10) / 10;
    d["roomTempOffset"] = cfg.s.tempOffset10 / 10.0;
  }
  d["psram"] = ESP.getFreePsram();
  String s;
  serializeJson(d, s);
  sendJson(200, s);
}

static void handleSettings() {
  JsonDocument d;
  if (deserializeJson(d, server.arg("plain"))) {
    sendJson(400, "{\"ok\":false}");
    return;
  }
  if (!d["rotate180"].isNull()) {
    cfg.s.rotate180 = d["rotate180"].as<bool>();
    displaySetRotation180(cfg.s.rotate180);
  }
  if (!d["updateUrl"].isNull()) cfg.s.updateUrl = d["updateUrl"].as<String>();
  configSave();
  sendJson(200, "{\"ok\":true}");
}

static void handleUploadDone() {
  bool ok = !Update.hasError();
  server.sendHeader("Connection", "close");
  server.send(ok ? 200 : 500, "text/plain", ok ? "OK" : updMsg);
  if (ok) {
    delay(800);
    ESP.restart();
  }
  updRunning = false;
}

static void handleUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    radioStop();
    updRunning = true;
    updProgress = 0;
    updMsg = "Update wird empfangen …";
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) updMsg = "Update konnte nicht starten";
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (Update.write(up.buf, up.currentSize) != up.currentSize) updMsg = "Schreibfehler";
    updProgress = min(99, (int)(Update.progress() / 29000));  // grob, Dateigroesse ca. 2,9 MB
  } else if (up.status == UPLOAD_FILE_END) {
    if (Update.end(true)) {
      updMsg = "Update fertig – Neustart";
      updProgress = 100;
    } else {
      updMsg = String("Update fehlgeschlagen: ") + Update.errorString();
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    updMsg = "Update abgebrochen";
    updRunning = false;
  }
}

static void startServer() {
  if (serverStarted) return;
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html; charset=utf-8", WEB_PAGE); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/stations", HTTP_GET, []() { sendJson(200, stationsToJson()); });
  server.on("/api/stations", HTTP_POST, []() {
    bool ok = stationsFromJson(server.arg("plain"));
    sendJson(ok ? 200 : 400, ok ? "{\"ok\":true}" : "{\"ok\":false}");
  });
  server.on("/api/search", HTTP_GET, []() { sendJson(200, radioSearchJson(server.arg("q"))); });
  server.on("/api/settings", HTTP_POST, handleSettings);
  server.on("/api/online-update", HTTP_POST, []() {
    onlineUpdateReq = cfg.s.updateUrl.length() > 8;
    sendJson(onlineUpdateReq ? 200 : 400, onlineUpdateReq ? "{\"ok\":true}" : "{\"ok\":false}");
  });
  server.on("/api/restart", HTTP_POST, []() {
    sendJson(200, "{\"ok\":true}");
    configSaveNow();
    delay(300);
    ESP.restart();
  });
  server.on("/update", HTTP_POST, handleUploadDone, handleUpload);
  server.onNotFound([]() { server.send(404, "text/plain", "Nicht gefunden"); });
  server.begin();
  serverStarted = true;
}

void netStartOnlineUpdate() { onlineUpdateReq = cfg.s.updateUrl.length() > 8; }

static void runOnlineUpdate() {
  onlineUpdateReq = false;
  if (!netConnected()) {
    updMsg = "Kein WLAN";
    return;
  }
  radioStop();
  updRunning = true;
  updProgress = 0;
  updMsg = "Update wird geladen …";
  // Anzeige vor dem langen Download einmal auffrischen
  for (int i = 0; i < 5; i++) {
    displayLoop();
    delay(20);
  }
  WiFiClientSecure client;
  client.setInsecure();
  httpUpdate.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  httpUpdate.rebootOnUpdate(false);
  httpUpdate.onProgress([](int cur, int total) {
    if (total > 0) updProgress = cur * 100 / total;
    static uint32_t last = 0;
    if (millis() - last > 300) {
      last = millis();
      displayLoop();
    }
  });
  webLock();  // waehrend des Updates keine anderen Abrufe
  t_httpUpdate_return r = httpUpdate.update(client, cfg.s.updateUrl);
  webUnlock();
  if (r == HTTP_UPDATE_OK) {
    updMsg = "Update fertig – Neustart";
    updProgress = 100;
    for (int i = 0; i < 10; i++) {
      displayLoop();
      delay(50);
    }
    configSaveNow();
    ESP.restart();
  } else if (r == HTTP_UPDATE_NO_UPDATES) {
    updMsg = "Kein Update gefunden";
  } else {
    updMsg = "Update fehlgeschlagen: " + httpUpdate.getLastErrorString();
  }
  updRunning = false;
}

void netBegin() {
  webBegin();
  WiFi.persistent(false);
  WiFi.onEvent(onWifiEvent);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("nachtwecker");
  WiFi.setSleep(false);
  WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK);
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "de.pool.ntp.org", "pool.ntp.org", "time.cloudflare.com");
  if (cfg.s.wifiSsid.length()) startAttempt(1);
}

void netLoop() {
  pollScan();
  pollConnect();
  if (WiFi.status() == WL_CONNECTED) {
    if (!mdnsStarted) {
      mdnsStarted = MDNS.begin("nachtwecker");
      if (mdnsStarted) MDNS.addService("http", "tcp", 80);
    }
    startServer();
  }
  if (serverStarted) server.handleClient();
  if (onlineUpdateReq) runOnlineUpdate();
}
