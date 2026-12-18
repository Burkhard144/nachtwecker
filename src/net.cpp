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

static WebServer server(80);
static bool serverStarted = false;
static bool mdnsStarted = false;
static int connState = 0;
static uint32_t connStart = 0;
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

void netConnect(const String& ssid, const String& pass) {
  cfg.s.wifiSsid = ssid;
  cfg.s.wifiPass = pass;
  configSaveNow();
  WiFi.disconnect();
  delay(50);
  WiFi.begin(ssid.c_str(), pass.c_str());
  connState = 1;
  connStart = millis();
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
  t_httpUpdate_return r = httpUpdate.update(client, cfg.s.updateUrl);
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
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("nachtwecker");
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "de.pool.ntp.org", "pool.ntp.org", "time.cloudflare.com");
  if (cfg.s.wifiSsid.length()) {
    WiFi.begin(cfg.s.wifiSsid.c_str(), cfg.s.wifiPass.c_str());
    connState = 1;
    connStart = millis();
  }
}

void netLoop() {
  pollScan();
  if (connState == 1) {
    if (WiFi.status() == WL_CONNECTED) connState = 2;
    else if (millis() - connStart > 20000) connState = 3;
  }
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
