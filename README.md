# Nachtwecker

Nachtwecker mit Internetradio für das **diymore / Guition JC3248W535**
(ESP32-S3, 3,5-Zoll-Touch, 320 × 480).

## Was er kann

- **Start:** große Uhr, Datum, Wetter, nächster Wecker
- **Radio:** Senderliste mit Favoriten, Lautstärke. Das Radio läuft weiter, auch wenn das Display aus ist.
- **Wecker:** bis zu 6 Wecker, einmalig oder an Wochentagen, Radio oder Signalton,
  wird sanft lauter, Schlummern (Dauer einstellbar)
- **Einstellungen:** WLAN, Helligkeit, Uhrfarbe, Nachtmodus mit eigener Helligkeit,
  Wetter-Ort, Display-Abschaltung
- Uhrzeit aus dem Internet, Sommer- und Winterzeit automatisch
- Updates über WLAN, ohne Kabel

## Teile

- Board JC3248W535 (diymore ESP32-S3 3,5")
- Lautsprecher an die Buchse **Speak** (zwei Lautsprecher in Reihe anschließen)
- USB-C-Netzteil 5 V

## Erstes Aufspielen mit dem Android-Handy

Einmalig auf GitHub einstellen:

1. Im Repository **Einstellungen (Settings)** → **Pages (Pages)** öffnen.
2. Bei **Quelle (Source)** die Option **GitHub Actions** wählen.
3. Unter **Actions (Actions)** den Ablauf **Firmware bauen** öffnen und
   **Workflow ausführen (Run workflow)** tippen. Nach ein paar Minuten ist er grün.

Dann aufspielen:

1. Am Handy in **Chrome** die Seite `https://burkhard144.github.io/nachtwecker/` öffnen.
2. Nachtwecker mit dem USB-Kabel ans Handy anstecken.
3. **Verbinden** tippen und das Gerät **USB JTAG/serial debug unit** wählen.
4. **Firmware aufspielen** tippen und warten, bis 100 % erreicht sind.

Wenn kein Gerät erscheint: Ein OTG-Adapter (USB-C auf USB-A) mit normalem
USB-Kabel hilft oft. Wenn das Verbinden fehlschlägt: **BOOT** gedrückt halten,
kurz **RESET** drücken, **BOOT** loslassen, dann noch einmal **Verbinden**.

## Einrichten am Gerät

1. Beim ersten Start öffnet sich die WLAN-Auswahl: Netz antippen, Passwort eingeben.
2. **Einstellungen → Wetter-Ort**: Ort eingeben, **Suchen**, Ort antippen.
3. **Wecker → Neuer Wecker**: Uhrzeit, **Einmalig** oder **Wochentage**, Sender wählen.

Die Stream-Adressen der Sender werden beim ersten Abspielen automatisch im
freien Senderverzeichnis radio-browser.info gesucht und gespeichert.

## Webseite des Nachtweckers

Unter **Einstellungen → WLAN** steht die Adresse, z. B. `http://192.168.2.34`.
Dort kann man im Handy-Browser:

- Sender suchen, hinzufügen, umbenennen, sortieren, löschen
- die Firmware aktualisieren
- das Bild um 180° drehen

## Updates

Jede Änderung im Repository baut automatisch eine neue Firmware und legt sie
unter **Releases (Releases)** ab. Am Gerät: **Einstellungen → WLAN → Update holen**.
Der Nachtwecker lädt die neue Version selbst und startet neu.
(Dafür muss das Repository **öffentlich (Public)** sein.)

## Technik

- PlatformIO mit pioarduino (Arduino-ESP32 3.3)
- LVGL 8.3, Arduino_GFX (AXS15231B über QSPI), ESP32-audioI2S, ArduinoJson
- Pins stehen in `src/board.h`. Falls die Berührung spiegelverkehrt ankommt,
  dort `TOUCH_SWAP_XY`, `TOUCH_INVERT_X` oder `TOUCH_INVERT_Y` umstellen.
- `sim/` baut die Oberfläche am PC und speichert Vorschaubilder.
- `docs/` ist die Flasher-Seite (esptool-js mit WebUSB für Android).
