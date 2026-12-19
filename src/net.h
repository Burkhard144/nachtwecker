#pragma once
#include <Arduino.h>
#include <vector>

struct WifiNet {
  String ssid;
  int rssi;
  bool secure;
};

void netBegin();
void netLoop();
bool netConnected();
String netSsid();
String netIp();
void netConnect(const String& ssid, const String& pass);  // speichert die Zugangsdaten
int netConnectAttempt();      // 1..3 waehrend des Verbindens
String netFailText();        // Klartext + Fehlercode nach Fehlschlag
int netConnectState();   // 0 nichts, 1 verbindet, 2 verbunden, 3 fehlgeschlagen
void netStartScan();
int netScanState();      // 0 nichts, 1 sucht, 2 fertig
std::vector<WifiNet> netScanResults();

// Online-Update
bool netUpdateRunning();
int netUpdateProgress();       // 0..100
String netUpdateMessage();
void netStartOnlineUpdate();   // nutzt cfg.s.updateUrl
