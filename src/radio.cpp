#include "radio.h"
#include "app.h"
#include "board.h"
#include "beep_wav.h"
#include <Audio.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "webget.h"
#include <ArduinoJson.h>

enum : uint8_t { CMD_PLAY = 1, CMD_STOP, CMD_VOL, CMD_BEEP };

struct Cmd {
  uint8_t type;
  int16_t station;
  uint8_t vol;
  char url[300];
  char search[80];
  char name[48];
};

static Audio* audio = nullptr;
static QueueHandle_t queue = nullptr;
static SemaphoreHandle_t mtx = nullptr;
static RadioStatus st;

// nur im Audio-Task benutzt
static bool wantPlay = false;
static bool beepMode = false;
static int curStation = -1;
static String curUrl, curSearch, curName;
static uint32_t lastAttempt = 0;
static uint8_t failCount = 0;
static volatile bool eofFlag = false;
static uint8_t curVolume = 50;

// gefundene Stream-Adresse fuer das Hauptprogramm
static int foundIdx = -1;
static String foundUrl, foundName;

// de1 wird abgeschaltet, de2 ist der deutsche Hauptserver
static const char* RB_HOSTS[] = {"de2.api.radio-browser.info", "fi1.api.radio-browser.info",
                                 "api.radio-browser.info", "de1.api.radio-browser.info",
                                 "nl1.api.radio-browser.info", "at1.api.radio-browser.info"};
static int lastRbError = 0;  // letzter Fehlercode des Senderverzeichnisses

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

// Fragt das freie Senderverzeichnis radio-browser.info ab
static bool rbQuery(const String& query, JsonDocument& doc, int limit) {
  if (WiFi.status() != WL_CONNECTED) return false;
  JsonDocument filter;
  filter[0]["name"] = true;
  filter[0]["url_resolved"] = true;
  filter[0]["codec"] = true;
  filter[0]["bitrate"] = true;
  filter[0]["countrycode"] = true;
  filter[0]["votes"] = true;
  for (const char* host : RB_HOSTS) {
    String url = String("https://") + host + "/json/stations/search?name=" + urlEncode(query) +
                 "&limit=" + limit + "&hidebroken=true&order=clickcount&reverse=true";
    String body;
    int code = webGet(url, body, true, 8000);
    if (code == 200) {
      DeserializationError e = deserializeJson(doc, body, DeserializationOption::Filter(filter));
      if (!e && doc.is<JsonArray>()) {
        lastRbError = 0;
        return true;
      }
      code = -200;  // Antwort unlesbar
    }
    lastRbError = code;
    Serial.printf("Senderverzeichnis %s: Fehler %d\n", host, code);
  }
  return false;
}

static bool findStream(const String& search, const String& name, String& outUrl) {
  JsonDocument doc;
  if (!rbQuery(search, doc, 20)) return false;
  int bestScore = -1;
  String best;
  String s1 = search, s2 = name;
  s1.toLowerCase();
  s2.toLowerCase();
  s1.trim();
  s2.trim();
  for (JsonObject o : doc.as<JsonArray>()) {
    String n = o["name"] | "";
    String u = o["url_resolved"] | "";
    String codec = o["codec"] | "";
    int br = o["bitrate"] | 0;
    String cc = o["countrycode"] | "";
    if (u.length() < 8) continue;
    n.trim();
    n.toLowerCase();
    codec.toUpperCase();
    int score = 0;
    if (n == s1 || n == s2) score += 100;
    else if (n.startsWith(s1)) score += 20;
    if (codec == "MP3") score += 6;
    else if (codec.startsWith("AAC")) score += 4;
    else if (codec == "OGG" || codec == "FLAC") score += 1;
    else score -= 10;
    if (cc == "DE") score += 2;
    if (u.startsWith("http://")) score += 3;  // ohne Verschluesselung: weniger Speicher
    if (br >= 128) score += 1;
    if (score > bestScore) {
      bestScore = score;
      best = u;
    }
  }
  if (bestScore < 0 || best.isEmpty()) return false;
  outUrl = best;
  return true;
}

String radioSearchJson(const String& query) {
  JsonDocument doc;
  if (!rbQuery(query, doc, 25)) return "[]";
  JsonDocument out;
  JsonArray arr = out.to<JsonArray>();
  for (JsonObject o : doc.as<JsonArray>()) {
    JsonObject r = arr.add<JsonObject>();
    r["name"] = o["name"];
    r["url"] = o["url_resolved"];
    r["codec"] = o["codec"];
    r["bitrate"] = o["bitrate"];
    r["country"] = o["countrycode"];
  }
  String s;
  serializeJson(out, s);
  return s;
}

static void setStatus(bool active, bool connecting, const String& name, const char* error) {
  lock();
  st.active = active;
  st.connecting = connecting;
  st.beep = beepMode;
  st.station = curStation;
  st.name = name;
  if (connecting) st.title = "";
  st.error = error ? error : "";
  unlock();
}

static void onAudioInfo(Audio::msg_t m) {
  switch (m.e) {
    case Audio::evt_streamtitle:
      lock();
      st.title = m.msg ? m.msg : "";
      unlock();
      break;
    case Audio::evt_eof:
      eofFlag = true;
      break;
    default:
      break;
  }
}

static void startBeep() {
  eofFlag = false;
  audio->connecttoFS(LittleFS, "/beep.wav");
  lastAttempt = millis();
}

static void startStream() {
  lastAttempt = millis();
  if (WiFi.status() != WL_CONNECTED) {
    setStatus(true, false, curName, "Kein WLAN");
    failCount++;
    return;
  }
  setStatus(true, true, curName, nullptr);
  if (curUrl.isEmpty()) {
    String u;
    if (!findStream(curSearch.length() ? curSearch : curName, curName, u)) {
      failCount++;
      lastAttempt = millis();
      if (lastRbError) {
        static char msg[64];
        snprintf(msg, sizeof(msg), "Senderliste nicht erreichbar (Fehler %d)", lastRbError);
        setStatus(true, false, curName, msg);
      } else {
        setStatus(true, false, curName, "Sender nicht gefunden");
      }
      return;
    }
    curUrl = u;
    lock();
    foundIdx = curStation;
    foundUrl = u;
    foundName = curName;
    unlock();
  }
  bool ok = audio->connecttohost(curUrl.c_str());
  lastAttempt = millis();
  if (ok) {
    failCount = 0;
    setStatus(true, false, curName, nullptr);
  } else {
    failCount++;
    setStatus(true, false, curName, "Verbindung fehlgeschlagen");
    // Adresse veraltet? Nach mehreren Fehlversuchen neu suchen
    if (failCount >= 3 && curSearch.length()) curUrl = "";
  }
}

static void handleCmd(const Cmd& c) {
  switch (c.type) {
    case CMD_PLAY:
      audio->stopSong();
      wantPlay = true;
      beepMode = false;
      failCount = 0;
      curStation = c.station;
      curUrl = c.url;
      curSearch = c.search;
      curName = c.name;
      startStream();
      break;
    case CMD_BEEP:
      audio->stopSong();
      wantPlay = true;
      beepMode = true;
      curStation = -1;
      curName = "Signalton";
      setStatus(true, false, curName, nullptr);
      startBeep();
      break;
    case CMD_STOP:
      wantPlay = false;
      beepMode = false;
      audio->stopSong();
      setStatus(false, false, curName, nullptr);
      break;
    case CMD_VOL:
      curVolume = c.vol;
      audio->setVolume(curVolume);
      break;
  }
}

static void supervise() {
  bool running = audio->isRunning();
  lock();
  st.playing = running;
  unlock();
  if (!wantPlay) return;
  uint32_t now = millis();
  if (beepMode) {
    if (eofFlag || (!running && now - lastAttempt > 1500)) startBeep();
    return;
  }
  if (!running) {
    uint32_t wait = 3000UL * (failCount < 10 ? (failCount + 1) : 10);
    if (now - lastAttempt > wait) startStream();
  }
}

static void audioTask(void*) {
  audio = new Audio();
  audio->setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio->setVolumeSteps(100);
  audio->setVolume(curVolume);
  audio->forceMono(true);
  audio->setConnectionTimeout(6000, 9000);
  Audio::audio_info_callback = onAudioInfo;
  for (;;) {
    Cmd c;
    TickType_t wait = (audio->isRunning() || wantPlay) ? 0 : pdMS_TO_TICKS(30);
    while (xQueueReceive(queue, &c, wait) == pdTRUE) {
      handleCmd(c);
      wait = 0;
    }
    audio->loop();
    supervise();
    vTaskDelay(1);
  }
}

void radioBegin() {
  mtx = xSemaphoreCreateMutex();
  queue = xQueueCreate(6, sizeof(Cmd));
  curVolume = cfg.s.volume;
  // Signalton als Datei ablegen
  File f = LittleFS.open("/beep.wav", "r");
  bool ok = f && f.size() == BEEP_WAV_LEN;
  if (f) f.close();
  if (!ok) {
    File w = LittleFS.open("/beep.wav", "w");
    if (w) {
      w.write(BEEP_WAV, BEEP_WAV_LEN);
      w.close();
    }
  }
  xTaskCreatePinnedToCore(audioTask, "audio", 12288, nullptr, 5, nullptr, 0);
}

static void send(const Cmd& c) {
  if (queue) xQueueSend(queue, &c, pdMS_TO_TICKS(50));
}

void radioPlayStation(int idx) {
  if (idx < 0 || idx >= (int)cfg.stations.size()) return;
  Cmd c = {};
  c.type = CMD_PLAY;
  c.station = idx;
  const Station& s = cfg.stations[idx];
  strlcpy(c.url, s.url.c_str(), sizeof(c.url));
  strlcpy(c.search, s.search.c_str(), sizeof(c.search));
  strlcpy(c.name, s.name.c_str(), sizeof(c.name));
  lock();
  st.active = true;
  st.connecting = true;
  st.station = idx;
  st.name = s.name;
  st.title = "";
  st.error = "";
  st.beep = false;
  unlock();
  send(c);
}

void radioPlayBeep() {
  Cmd c = {};
  c.type = CMD_BEEP;
  lock();
  st.active = true;
  st.beep = true;
  st.name = "Signalton";
  st.station = -1;
  unlock();
  send(c);
}

void radioStop() {
  Cmd c = {};
  c.type = CMD_STOP;
  lock();
  st.active = false;
  st.connecting = false;
  unlock();
  send(c);
}

void radioSetVolume(uint8_t v) {
  Cmd c = {};
  c.type = CMD_VOL;
  c.vol = v > 100 ? 100 : v;
  send(c);
}

RadioStatus radioStatus() {
  RadioStatus r;
  if (!mtx) return r;
  lock();
  r = st;
  unlock();
  return r;
}

bool radioIsActive() {
  if (!mtx) return false;
  lock();
  bool a = st.active;
  unlock();
  return a;
}

void radioLoop() {
  int idx = -1;
  String url, name;
  lock();
  if (foundIdx >= 0) {
    idx = foundIdx;
    url = foundUrl;
    name = foundName;
    foundIdx = -1;
  }
  unlock();
  if (idx >= 0 && idx < (int)cfg.stations.size() && cfg.stations[idx].name == name) {
    cfg.stations[idx].url = url;
    configSave();
    Serial.printf("Stream fuer %s gefunden: %s\n", name.c_str(), url.c_str());
  }
}
