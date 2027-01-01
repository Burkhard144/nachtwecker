// PC-Vorschau: baut die echte Oberflaeche (ui.cpp) und speichert Bilder
#include "../src/ui.cpp"
#include <stdlib.h>

extern RadioStatus simRadio;
extern bool simRinging;
extern time_t simNow;
extern int simGeo;
void simAdvance(uint32_t ms);

static lv_color_t fb[SCR_W * SCR_H];
static lv_color_t drawbuf[SCR_W * 40];
static void simFlush(lv_disp_drv_t* d, const lv_area_t* a, lv_color_t* p) {
  for (int y = a->y1; y <= a->y2; y++)
    for (int x = a->x1; x <= a->x2; x++) fb[y * SCR_W + x] = *p++;
  lv_disp_flush_ready(d);
}
static void pump(int n = 8) {
  for (int i = 0; i < n; i++) { simAdvance(40); lv_timer_handler(); }
  lv_obj_invalidate(lv_scr_act());
  lv_obj_invalidate(lv_layer_top());
  lv_refr_now(NULL);
}
static void shot(const char* name) {
  pump();
  char path[128];
  snprintf(path, sizeof(path), "out/%s.ppm", name);
  FILE* f = fopen(path, "wb");
  fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
  for (int i = 0; i < SCR_W * SCR_H; i++) {
    uint16_t c = fb[i].full;
    uint8_t r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
    fputc(r, f); fputc(g, f); fputc(b, f);
  }
  fclose(f);
  printf("%s\n", path);
}

extern int simConn;
int main() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  struct tm t = {};
  t.tm_year = 2026 - 1900; t.tm_mon = 11; t.tm_mday = 17; t.tm_hour = 22; t.tm_min = 47; t.tm_isdst = -1;
  simNow = mktime(&t);

  cfg.stations = {{"Absolut Classics", "absolut oldie classics", "", true}, {"Oldie Antenne", "OLDIE ANTENNE", "", true},
                  {"Antenne NRW", "ANTENNE NRW", "", false}, {"80s80s", "80s80s", "", false}};
  Alarm a1; a1.enabled = true; a1.hour = 6; a1.minute = 30; a1.days = 0x1F; a1.station = 0; a1.volume = 50;
  Alarm a2; a2.enabled = true; a2.hour = 8; a2.minute = 15; a2.once = true; a2.onceDay = dayNumber(simNow) + 1; a2.station = 0;
  cfg.alarms = {a1, a2};
  cfg.s.city = "Köln"; cfg.s.wifiSsid = "Heimnetz";
  simRadio.active = true; simRadio.playing = true; simRadio.station = 0; simRadio.name = "Absolut Classics";
  simRadio.title = "The Beatles – Here Comes the Sun";

  lv_init();
  static lv_disp_draw_buf_t db;
  lv_disp_draw_buf_init(&db, drawbuf, NULL, SCR_W * 40);
  static lv_disp_drv_t dd;
  lv_disp_drv_init(&dd);
  dd.hor_res = SCR_W; dd.ver_res = SCR_H; dd.flush_cb = simFlush; dd.draw_buf = &db;
  lv_disp_drv_register(&dd);

  uiBegin();
  setPage(0); shot("01_start");
  setPage(1); shot("02_radio");
  setPage(2); shot("03_wecker");
  setPage(3); shot("04_einstellungen");
  openEdit(1); shot("05_wecker_bearbeiten_einmalig");

  openEdit(0); shot("06_wecker_bearbeiten_wochentage");
  setPage(0);
  simRinging = true; pump(); shot("07_wecker_klingelt");
  simRinging = false; pump();
  lv_scr_load(scrNight); lastMinuteShown = -1; shot("08_nachtansicht");
  setPage(3); openWifiDialog(); lastScanShown = -1; shot("09_wlan");
  openPassDialog("Heimnetz"); lv_textarea_set_text(dlgTa, "geheim123"); shot("10_wlan_passwort");
  simConn = 3; openWifiDialog(); lastScanShown = -1; shot("14_wlan_fehler"); simConn = 2;
  openCityDialog(); shot("11_ort_suchen");
  simGeo = 2; lastGeoShown = -1; pump(); shot("12_ort_ergebnis");
  closeModal(); openNightDialog(); shot("13_nachtzeit");
  closeModal(); cfg.s.displayOff = 2; openOffDialog(); shot("15_display_aus");
  closeModal(); openTempDialog(); shot("16_temperatur");
  closeModal(); refreshSettings(); setPage(3); shot("04b_einstellungen");
  closeModal();
  return 0;
}
