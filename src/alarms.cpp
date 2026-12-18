#include "alarms.h"
#include "radio.h"
#include "display.h"
#include <WiFi.h>

static bool ringing = false;
static int ringIdx = -1;
static uint32_t ringStart = 0;
static time_t snoozeUntil = 0;
static int snoozeIdx = -1;
static int lastCheckedMinute = -1;
static uint32_t lastRamp = 0;
static uint8_t rampVol = 0;
static bool usingBeep = false;
static bool radioWasOnBefore = false;

static time_t makeLocal(int32_t day, int hour, int minute) {
  // Tag -> Datum, dann mktime (beruecksichtigt Sommerzeit)
  int z = day + 719468;
  int era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int y = (int)yoe + era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  unsigned d = doy - (153 * mp + 2) / 5 + 1;
  unsigned m = mp < 10 ? mp + 3 : mp - 9;
  y += (m <= 2);
  struct tm t = {};
  t.tm_year = y - 1900;
  t.tm_mon = m - 1;
  t.tm_mday = d;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_isdst = -1;
  return mktime(&t);
}

time_t alarmNextOccurrence(const Alarm& a, time_t from) {
  if (!a.enabled) return 0;
  int32_t today = dayNumber(from);
  if (a.once) {
    time_t t = makeLocal(a.onceDay, a.hour, a.minute);
    return t > from ? t : 0;
  }
  if ((a.days & 0x7F) == 0) return 0;
  for (int i = 0; i < 8; i++) {
    time_t t = makeLocal(today + i, a.hour, a.minute);
    if (t <= from) continue;
    struct tm lt = localTm(t);
    if (a.days & (1 << weekdayMon0(lt))) return t;
  }
  return 0;
}

int32_t alarmOnceDayFor(uint8_t hour, uint8_t minute) {
  time_t now = nowTime();
  int32_t today = dayNumber(now);
  time_t t = makeLocal(today, hour, minute);
  return t > now ? today : today + 1;
}

bool alarmNext(time_t& when, int& idx) {
  if (!timeValid()) return false;
  time_t now = nowTime();
  when = 0;
  idx = -1;
  if (snoozeUntil > now) {
    when = snoozeUntil;
    idx = snoozeIdx;
  }
  for (size_t i = 0; i < cfg.alarms.size(); i++) {
    time_t t = alarmNextOccurrence(cfg.alarms[i], now);
    if (t && (when == 0 || t < when)) {
      when = t;
      idx = (int)i;
    }
  }
  return when != 0;
}

static void startRing(int idx) {
  if (idx < 0 || idx >= (int)cfg.alarms.size()) return;
  radioWasOnBefore = radioIsActive() && !ringing;
  ringing = true;
  ringIdx = idx;
  ringStart = millis();
  snoozeUntil = 0;
  const Alarm& a = cfg.alarms[idx];
  rampVol = a.volume / 6;
  if (rampVol < 4) rampVol = 4;
  radioSetVolume(rampVol);
  lastRamp = millis();
  usingBeep = a.station < 0 || a.station >= (int)cfg.stations.size() || WiFi.status() != WL_CONNECTED;
  if (usingBeep) radioPlayBeep();
  else radioPlayStation(a.station);
  displayWake();
  Serial.printf("Wecker %d klingelt\n", idx);
}

void alarmTest(int idx) { startRing(idx); }

bool alarmRinging() { return ringing; }
int alarmRingingIndex() { return ringIdx; }
bool alarmSnoozing() { return snoozeUntil > nowTime(); }
time_t alarmSnoozeUntil() { return snoozeUntil; }

static void finishOnce(int idx) {
  if (idx >= 0 && idx < (int)cfg.alarms.size() && cfg.alarms[idx].once) {
    cfg.alarms[idx].enabled = false;
    configSave();
  }
}

void alarmSnooze() {
  if (!ringing) return;
  ringing = false;
  snoozeIdx = ringIdx;
  snoozeUntil = nowTime() + (time_t)cfg.s.snooze * 60;
  radioStop();
  radioSetVolume(cfg.s.volume);
  displayWake();
}

void alarmStop() {
  bool wasSnoozing = snoozeUntil > 0;
  int idx = ringing ? ringIdx : snoozeIdx;
  ringing = false;
  snoozeUntil = 0;
  snoozeIdx = -1;
  if (radioIsActive() || wasSnoozing) radioStop();
  radioSetVolume(cfg.s.volume);
  finishOnce(idx);
  ringIdx = -1;
  displayWake();
}

void alarmsLoop() {
  if (!timeValid()) return;
  time_t now = nowTime();
  struct tm lt = localTm(now);

  if (ringing) {
    const Alarm& a = cfg.alarms[ringIdx];
    // sanft lauter werden (ca. 45 Sekunden bis zur eingestellten Lautstaerke)
    if (millis() - lastRamp > 1500 && rampVol < a.volume) {
      lastRamp = millis();
      rampVol += (a.volume / 30) + 1;
      if (rampVol > a.volume) rampVol = a.volume;
      radioSetVolume(rampVol);
    }
    // Radio kommt nicht zustande -> Signalton
    if (!usingBeep && millis() - ringStart > 20000) {
      RadioStatus rs = radioStatus();
      if (!rs.playing) {
        usingBeep = true;
        radioPlayBeep();
      }
    }
    // nach 30 Minuten von selbst aus
    if (millis() - ringStart > 30UL * 60 * 1000) alarmStop();
    return;
  }

  if (snoozeUntil && now >= snoozeUntil) {
    int idx = snoozeIdx;
    snoozeUntil = 0;
    startRing(idx);
    return;
  }

  int m = lt.tm_hour * 60 + lt.tm_min;
  if (m == lastCheckedMinute) return;
  lastCheckedMinute = m;
  int32_t today = dayNumber(now);
  for (size_t i = 0; i < cfg.alarms.size(); i++) {
    const Alarm& a = cfg.alarms[i];
    if (!a.enabled || a.hour != lt.tm_hour || a.minute != lt.tm_min) continue;
    bool match = a.once ? (a.onceDay == today) : (a.days & (1 << weekdayMon0(lt)));
    if (match) {
      startRing((int)i);
      break;
    }
  }
}
