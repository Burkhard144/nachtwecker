#pragma once
// LVGL legt seine Objekte im grossen PSRAM ab, damit der knappe interne
// Speicher fuer WLAN und verschluesselte Verbindungen (HTTPS) frei bleibt.
#include <stdlib.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
static inline void* lv_psram_malloc(size_t s) {
  void* p = heap_caps_malloc(s, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : malloc(s);
}
static inline void* lv_psram_realloc(void* p, size_t s) {
  void* n = heap_caps_realloc(p, s, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return n ? n : realloc(p, s);
}
#else
#define lv_psram_malloc malloc
#define lv_psram_realloc realloc
#endif
