#pragma once
#include <Arduino.h>

struct RadioStatus {
  bool active = false;      // Radio soll laufen (oder Signalton)
  bool playing = false;     // Ton laeuft gerade
  bool connecting = false;  // Verbindung wird aufgebaut / Sender wird gesucht
  bool beep = false;        // Signalton statt Radio
  int station = -1;
  String name;              // Sendername
  String title;             // aktueller Titel (vom Sender)
  String error;
};

void radioBegin();
void radioLoop();                     // im Hauptprogramm aufrufen (uebernimmt gefundene Adressen)
void radioPlayStation(int idx);
void radioStop();
void radioSetVolume(uint8_t v);       // 0..100, sofort
void radioPlayBeep();
RadioStatus radioStatus();
bool radioIsActive();
// Senderverzeichnis durchsuchen (blockiert, fuer die Webseite)
String radioSearchJson(const String& query);
