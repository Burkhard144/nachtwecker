// Gemeinsame Daten: Einstellungen, Sender, Wecker, Zeit-Hilfen
#pragma once
#include <Arduino.h>
#include <vector>
#include <time.h>

#ifndef NW_BUILD
#define NW_BUILD 0
#endif
#define NW_STR2(x) #x
#define NW_STR(x) NW_STR2(x)
#define NW_VERSION "1.0." NW_STR(NW_BUILD)
// Adresse fuer Online-Updates (wird beim Bauen auf GitHub eingetragen)
#ifndef NW_UPDATE_URL
#define NW_UPDATE_URL ""
#endif
#define MAX_STATIONS 24
#define MAX_ALARMS 6

struct Station {
  String name;    // Anzeigename
  String search;  // Suchbegriff fuer das Senderverzeichnis (radio-browser.info)
  String url;     // Stream-Adresse (wird beim ersten Abspielen gesucht, wenn leer)
  bool fav = false;
};

struct Alarm {
  bool enabled = true;
  uint8_t hour = 6;
  uint8_t minute = 30;
  bool once = false;      // einmaliger Wecker
  uint8_t days = 0x1F;    // Bit0 = Montag ... Bit6 = Sonntag
  int32_t onceDay = 0;    // Kalendertag (Tage seit 1970) fuer einmalige Wecker
  int8_t station = 0;     // Index in der Senderliste, -1 = Signalton
  uint8_t volume = 50;    // 0..100
};

struct Settings {
  uint8_t brightness = 70;       // 5..100 %
  uint8_t clockColor = 0;        // Index in CLOCK_COLORS
  bool nightEnabled = true;
  uint16_t nightFrom = 22 * 60;  // Minuten nach Mitternacht
  uint16_t nightTo = 6 * 60 + 30;
  uint8_t nightBrightness = 10;  // 1..100 %
  uint8_t displayOff = 0;        // 0 = nie, 1 = 1 Min, 2 = 5 Min, 3 = 15 Min
  uint8_t displayOffNight = 0;   // dasselbe fuer die Nachtzeit (Standard: nie)
  int16_t tempOffset10 = -30;    // Korrektur Raumtemperatur in 0,1 °C (Board waermt den Sensor)
  String city;
  float lat = NAN;
  float lon = NAN;
  uint8_t volume = 50;
  int8_t lastStation = 0;
  uint8_t snooze = 9;            // Minuten
  bool rotate180 = false;
  String wifiSsid;
  String wifiPass;
  bool wifiLowTx = false;  // WLAN mit reduzierter Sendeleistung (manche Boards brauchen das)
  String updateUrl;
};

struct Config {
  Settings s;
  std::vector<Station> stations;
  std::vector<Alarm> alarms;
};

extern Config cfg;
extern volatile uint32_t stationsRev;   // zaehlt Aenderungen der Senderliste

extern const uint32_t CLOCK_COLORS[6];
extern const char* const CLOCK_COLOR_NAMES[6];
extern const uint16_t DISPLAY_OFF_MIN[4];

void configBegin();          // LittleFS starten und Einstellungen laden
void configSave();           // verzoegert speichern (schont den Flash)
void configSaveNow();
void configLoop();
String stationsToJson();
bool stationsFromJson(const String& json);

// Zeit
bool timeValid();
time_t nowTime();
struct tm localTm(time_t t);
int32_t dayNumber(time_t t);           // Tage seit 1970 (Ortszeit)
int minutesOfDay(const struct tm& t);
bool inNightWindow(const struct tm& t);

extern const char* const WEEKDAY_LONG[7];   // Index 0 = Sonntag (wie tm_wday)
extern const char* const WEEKDAY_SHORT[7];
extern const char* const MONTH_LONG[12];
extern const char* const MONTH_SHORT[12];
int weekdayMon0(const struct tm& t);         // 0 = Montag ... 6 = Sonntag
