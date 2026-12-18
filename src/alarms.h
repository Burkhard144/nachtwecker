#pragma once
#include <Arduino.h>
#include "app.h"

void alarmsLoop();
bool alarmRinging();
int alarmRingingIndex();
void alarmSnooze();
void alarmStop();
bool alarmSnoozing();
time_t alarmSnoozeUntil();
// naechste Weckzeit (beruecksichtigt auch Schlummern); false, wenn keiner aktiv
bool alarmNext(time_t& when, int& idx);
time_t alarmNextOccurrence(const Alarm& a, time_t from);
int32_t alarmOnceDayFor(uint8_t hour, uint8_t minute);  // naechster Tag fuer einmaligen Wecker
void alarmTest(int idx);   // Wecker sofort ausloesen (zum Ausprobieren)
