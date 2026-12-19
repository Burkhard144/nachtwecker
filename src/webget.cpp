#include "webget.h"
#include "app.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

static SemaphoreHandle_t webMtx = nullptr;

void webBegin() {
  if (!webMtx) webMtx = xSemaphoreCreateMutex();
}
void webLock() {
  webBegin();
  xSemaphoreTake(webMtx, portMAX_DELAY);
}
void webUnlock() { xSemaphoreGive(webMtx); }

static int doGet(const String& url, String& body, uint32_t timeoutMs) {
  bool tls = url.startsWith("https://");
  WiFiClient plain;
  WiFiClientSecure* sec = nullptr;
  HTTPClient http;
  http.setTimeout(timeoutMs);
  http.setConnectTimeout(8000);
  http.setUserAgent("Nachtwecker/" NW_VERSION " (ESP32)");
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  bool ok;
  if (tls) {
    sec = new WiFiClientSecure();
    sec->setInsecure();
    ok = http.begin(*sec, url);
  } else {
    ok = http.begin(plain, url);
  }
  if (!ok) {
    delete sec;
    return -100;
  }
  int code = http.GET();
  if (code == 200) body = http.getString();
  http.end();
  delete sec;
  Serial.printf("Abruf %d: %s\n", code, url.c_str());
  return code;
}

int webGet(const String& url, String& body, bool tryPlainFirst, uint32_t timeoutMs) {
  if (WiFi.status() != WL_CONNECTED) return -101;
  webLock();
  int code = -100;
  if (tryPlainFirst && url.startsWith("https://")) code = doGet("http://" + url.substring(8), body, timeoutMs);
  if (code != 200) code = doGet(url, body, timeoutMs);
  webUnlock();
  return code;
}
