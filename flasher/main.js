// Flasher fuer den Nachtwecker: spielt die Firmware ueber USB direkt aus Chrome auf.
// Auf Android ohne Web Serial wird WebUSB (web-serial-polyfill) benutzt.
import { ESPLoader, Transport } from "esptool-js";
import { serial as usbSerial } from "web-serial-polyfill";

const $ = (id) => document.getElementById(id);
const logBox = $("log");
let transport = null;
let loader = null;
let fwData = null;

function log(t) {
  logBox.textContent += t + "\n";
  logBox.scrollTop = logBox.scrollHeight;
}
function status(t, cls) {
  const s = $("status");
  s.textContent = t;
  s.className = "status " + (cls || "");
}
// Aktuelle Versionsnummer anzeigen
fetch("firmware/version.txt", { cache: "no-store" })
  .then((r) => (r.ok ? r.text() : ""))
  .then((v) => {
    if (v.trim()) $("ver").textContent = " · Version " + v.trim();
  })
  .catch(() => {});

const terminal = { clean() {}, writeLine: (d) => log(d), write: (d) => log(d) };

function api() {
  if ($("usb").checked) return usbSerial;
  if ("serial" in navigator) return navigator.serial;
  if ("usb" in navigator) return usbSerial;
  return null;
}

async function connect() {
  const a = api();
  if (!a) {
    status("Dieser Browser kann nicht per USB flashen. Bitte Chrome verwenden.", "err");
    return;
  }
  try {
    $("connect").disabled = true;
    status("Gerät auswählen …");
    const port = await a.requestPort({ filters: [{ usbVendorId: 0x303a }] });
    transport = new Transport(port, false);
    loader = new ESPLoader({ transport, baudrate: 921600, romBaudrate: 115200, terminal });
    status("Verbinde mit dem Nachtwecker …");
    const chip = await loader.main();
    log("Erkannt: " + chip);
    status("Verbunden: " + chip + ". Jetzt „Firmware aufspielen“ tippen.", "ok");
    $("flash").disabled = false;
  } catch (e) {
    console.error(e);
    log("Fehler: " + (e && e.message ? e.message : e));
    status("Verbindung fehlgeschlagen. Tipps unten beachten und noch einmal versuchen.", "err");
    $("connect").disabled = false;
    try { if (transport) await transport.disconnect(); } catch (_) {}
    transport = null;
  }
}

async function loadFirmware() {
  const f = $("file").files[0];
  if (f) return new Uint8Array(await f.arrayBuffer());
  const r = await fetch("firmware/nachtwecker-komplett.bin", { cache: "no-store" });
  if (!r.ok) throw new Error("Firmware-Datei nicht gefunden – bitte unten selbst auswählen.");
  return new Uint8Array(await r.arrayBuffer());
}

async function flash() {
  if (!loader) return;
  $("flash").disabled = true;
  try {
    status("Firmware wird geladen …");
    fwData = await loadFirmware();
    log("Firmware: " + Math.round(fwData.length / 1024) + " KB");
    status("Wird aufgespielt – Kabel nicht abziehen …");
    $("bar").style.display = "block";
    await loader.writeFlash({
      fileArray: [{ data: fwData, address: 0x0 }],
      flashSize: "keep",
      flashMode: "keep",
      flashFreq: "keep",
      eraseAll: $("erase").checked,
      compress: true,
      reportProgress: (i, written, total) => {
        $("bar").value = Math.round((written / total) * 100);
      },
    });
    status("Fertig! Der Nachtwecker startet neu …", "ok");
    log("Aufspielen erfolgreich.");
    try { await loader.after("hard_reset"); } catch (_) {}
    try { await transport.disconnect(); } catch (_) {}
    status("Fertig! Falls das Display dunkel bleibt: einmal die Taste RESET drücken.", "ok");
  } catch (e) {
    console.error(e);
    log("Fehler: " + (e && e.message ? e.message : e));
    status("Aufspielen fehlgeschlagen. Noch einmal verbinden und erneut versuchen.", "err");
    $("connect").disabled = false;
  }
}

$("connect").addEventListener("click", connect);
$("flash").addEventListener("click", flash);
if (!("serial" in navigator)) $("usb").checked = true;
if (!("serial" in navigator) && !("usb" in navigator)) {
  status("Bitte diese Seite in Google Chrome öffnen.", "err");
  $("connect").disabled = true;
}
