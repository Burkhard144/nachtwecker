#pragma once
#include <Arduino.h>
#include <vector>

struct WeatherData {
  bool valid = false;
  float temp = 0;
  float tmax = 0;
  float tmin = 0;
  int code = 0;
  bool isDay = true;
};

struct GeoResult {
  String name;
  String region;
  float lat;
  float lon;
};

void weatherBegin();
void weatherRefresh();                 // baldige Aktualisierung anstossen
WeatherData weatherGet();
const char* weatherText(int code);
const char* weatherIcon(int code, bool day);  // Symbol aus nw_icon_*

// Ortssuche (laeuft im Hintergrund)
void geoSearch(const String& q);
int geoError();                        // Fehlercode der letzten Ortssuche
int geoState();                         // 0 bereit, 1 sucht, 2 fertig, 3 Fehler
std::vector<GeoResult> geoResults();
