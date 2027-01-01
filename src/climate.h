#pragma once
#include <Arduino.h>

// Raumklima-Sensor AHT20 an der Buchse oben rechts (IO17 = SDA, IO18 = SCL).
// Fehlt der Sensor, laeuft alles normal weiter; er wird regelmaessig neu gesucht.
void climateBegin();
void climateLoop();
bool climateOk();          // Sensor vorhanden und Messwert aktuell
float climateTemp();       // Grad Celsius, mit Korrektur aus den Einstellungen
float climateTempRaw();    // Grad Celsius, wie gemessen
float climateHum();        // relative Feuchte in Prozent, passend zur korrigierten Temperatur
const char* climateDiag(); // Zustand als Klartext fuer die Anzeige
