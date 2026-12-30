// Nachtwecker mit Internetradio
// Board: JC3248W535 (diymore ESP32-S3, 3,5" Touch, 320x480)
#include <Arduino.h>
#include <lvgl.h>
#include "app.h"
#include "display.h"
#include "ui.h"
#include "net.h"
#include "radio.h"
#include "weather.h"
#include "alarms.h"
#include "climate.h"

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\nNachtwecker %s startet\n", NW_VERSION);
  configBegin();
  displayBegin();
  displaySetRotation180(cfg.s.rotate180);
  uiBegin();
  displaySetTarget(cfg.s.brightness);
  netBegin();
  radioBegin();
  radioSetVolume(cfg.s.volume);
  weatherBegin();
  climateBegin();
}

void loop() {
  displayLoop();
  netLoop();
  radioLoop();
  alarmsLoop();
  configLoop();
  climateLoop();
  delay(2);
}
