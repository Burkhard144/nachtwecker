#pragma once
#include <Arduino.h>

void displayBegin();
void displayLoop();                 // LVGL bedienen, Helligkeit sanft nachfuehren
void displaySetTarget(uint8_t pct); // gewuenschte Helligkeit 0..100 (0 = aus)
void displayWake();                 // Beruehrung/Alarm: Leerlauf-Zaehler zuruecksetzen
uint32_t displayIdleMs();
bool displayTouchActive();
void displaySetRotation180(bool r);
