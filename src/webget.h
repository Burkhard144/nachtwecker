#pragma once
#include <Arduino.h>

// Ruft eine Web-Adresse ab. Bei "https://" wird zuerst die unverschluesselte
// Variante versucht (braucht kaum Speicher), danach HTTPS.
// Es laeuft immer nur ein Abruf gleichzeitig.
// Rueckgabe: 200 = ok, sonst HTTP-Code oder negativer Fehlercode.
int webGet(const String& url, String& body, bool tryPlainFirst = true, uint32_t timeoutMs = 10000);
void webBegin();
void webLock();
void webUnlock();
