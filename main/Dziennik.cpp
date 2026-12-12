#include "Dziennik.h"

#include <cstdio>
#include <cstring>

#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_cpu_utils.h"
#include "esp_debug_helpers.h"
#include "esp_heap_caps.h"
#include "esp_private/cache_utils.h"
#include "esp_private/panic_internal.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "xtensa_context.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "nvs.h"

namespace dziennik {

static const char* TAG = "dziennik";
static constexpr uint32_t ZNACZNIK = 0x41554449;   // "AUDI": pamięć RTC przetrwała reset
static constexpr int WPISOW = 10;

// pamięć RTC nie jest czyszczona przy restarcie programu, panice i watchdogu (przy zaniku zasilania tak)
struct Rtc {
  uint32_t znacznik;
  uint32_t dzialal_s;
  char powod[48];
};
static RTC_NOINIT_ATTR Rtc rtc;

// „czarna skrzynka”: przy panice (błąd programu) handler zapisuje tu, co się stało – pamięć RTC przetrwa
// restart; po starcie trafia do NVS („panika”) i do /api/resety. Adresy tłumaczy się na linie kodu
// poleceniem xtensa-esp32-elf-addr2line -e audioesp.elf <adresy> (plik ELF tej samej wersji).
static constexpr int GLEBOKOSC = 16;
struct Panika {
  uint32_t znacznik;
  uint32_t pc[GLEBOKOSC];            // ślad wywołań (backtrace), pc[0] = miejsce błędu
  uint8_t ile;
  uint8_t rdzen;
  uint8_t wyjatek;                   // panic_exception_t
  char przyczyna[64];                // np. „LoadProhibited”, „abort() was called…”
  char zadanie[16];                  // nazwa zadania FreeRTOS
  uint32_t wolna_wewn, min_wewn;     // wolna pamięć wewnętrzna teraz i najmniej od startu
  uint32_t wolny_psram;
  uint32_t dzialal_s;
};
static RTC_NOINIT_ATTR Panika rtcPanika;
static Panika ostatnia;              // odczytana z NVS przy starcie (ostatnia zapisana panika)
static char ostatniaWersja[16];

extern "C" bool g_panic_abort;
extern "C" char* g_panic_abort_details;
extern "C" void __real_esp_panic_handler(panic_info_t* info);

static void IRAM_ATTR kopiuj(char* cel, const char* zrodlo, size_t n) {
  size_t i = 0;
  if (zrodlo)
    for (; i + 1 < n && zrodlo[i]; i++) cel[i] = zrodlo[i];
  cel[i] = 0;
}

// owija esp_panic_handler (-Wl,--wrap w main/CMakeLists.txt): zapis do RTC, potem zwykła obsługa
extern "C" void IRAM_ATTR __wrap_esp_panic_handler(panic_info_t* info) {
  Panika& p = rtcPanika;
  p.znacznik = ZNACZNIK;
  p.rdzen = (uint8_t)info->core;
  p.wyjatek = (uint8_t)info->exception;
  p.dzialal_s = rtc.dzialal_s;
  p.ile = 0;
  p.przyczyna[0] = 0;
  p.zadanie[0] = 0;
  bool pamiec = spi_flash_cache_enabled();   // napisy i sterta czytelne tylko przy włączonej pamięci podręcznej
  if (pamiec) {
    kopiuj(p.przyczyna, g_panic_abort && g_panic_abort_details ? g_panic_abort_details : info->reason,
           sizeof p.przyczyna);
    TaskHandle_t t = xTaskGetCurrentTaskHandleForCore(info->core);
    if (t) kopiuj(p.zadanie, pcTaskGetName(t), sizeof p.zadanie);
    p.wolna_wewn = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    p.min_wewn = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
    p.wolny_psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
  }
  if (info->frame) {
    const XtExcFrame* f = (const XtExcFrame*)info->frame;
    esp_backtrace_frame_t ramka = {.pc = (uint32_t)f->pc, .sp = (uint32_t)f->a1, .next_pc = (uint32_t)f->a0,
                                  .exc_frame = (void*)f};
    p.pc[p.ile++] = esp_cpu_process_stack_pc(ramka.pc);
    while (p.ile < GLEBOKOSC && ramka.next_pc && esp_backtrace_get_next_frame(&ramka))
      p.pc[p.ile++] = esp_cpu_process_stack_pc(ramka.pc);
  }
  __real_esp_panic_handler(info);
}

struct Wpis {
  uint8_t przyczyna;        // esp_reset_reason_t
  uint32_t dzialal_s;       // 0 = nieznane (zanik zasilania)
  char powod[48];
};
static Wpis wpisy[WPISOW];

static const char* nazwa(int r) {
  switch (r) {
    case ESP_RST_POWERON: return "włączenie zasilania";
    case ESP_RST_EXT: return "przycisk EN";
    case ESP_RST_SW: return "restart programu";
    case ESP_RST_PANIC: return "błąd programu";
    case ESP_RST_INT_WDT: return "watchdog przerwań";
    case ESP_RST_TASK_WDT: return "watchdog zadań";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "spadek napięcia";
    default: return "nieznana";
  }
}

static void licznik(void*) { rtc.dzialal_s = esp_timer_get_time() / 1000000; }

void start() {
  nvs_handle_t h;
  if (nvs_open("dziennik", NVS_READWRITE, &h) == ESP_OK) {
    size_t dl = sizeof wpisy;
    if (nvs_get_blob(h, "wpisy", wpisy, &dl) != ESP_OK || dl != sizeof wpisy) memset(wpisy, 0, sizeof wpisy);
    memmove(&wpisy[1], &wpisy[0], sizeof(Wpis) * (WPISOW - 1));
    Wpis& w = wpisy[0];
    memset(&w, 0, sizeof w);
    w.przyczyna = esp_reset_reason();
    if (rtc.znacznik == ZNACZNIK) {
      w.dzialal_s = rtc.dzialal_s;
      if (w.przyczyna == ESP_RST_SW) strncpy(w.powod, rtc.powod, sizeof w.powod - 1);
    }
    nvs_set_blob(h, "wpisy", wpisy, sizeof wpisy);
    nvs_commit(h);
    nvs_close(h);
    ESP_LOGW(TAG, "poprzedni reset: %s%s%s, działał %u s", nazwa(w.przyczyna), w.powod[0] ? " – " : "", w.powod,
             (unsigned)w.dzialal_s);
  }
  // panika z poprzedniego uruchomienia: zapis trwały (NVS „panika”) razem z wersją programu
  if (nvs_open("dziennik", NVS_READWRITE, &h) == ESP_OK) {
    if (esp_reset_reason() == ESP_RST_PANIC && rtcPanika.znacznik == ZNACZNIK) {
      nvs_set_blob(h, "panika", &rtcPanika, sizeof rtcPanika);
      nvs_set_str(h, "panika_wer", esp_app_get_description()->version);
      nvs_commit(h);
      ESP_LOGE(TAG, "panika: %s (zadanie %s, pc 0x%08lx)", rtcPanika.przyczyna, rtcPanika.zadanie,
               (unsigned long)rtcPanika.pc[0]);
    }
    size_t dl = sizeof ostatnia;
    if (nvs_get_blob(h, "panika", &ostatnia, &dl) != ESP_OK || dl != sizeof ostatnia) memset(&ostatnia, 0, sizeof ostatnia);
    dl = sizeof ostatniaWersja;
    if (nvs_get_str(h, "panika_wer", ostatniaWersja, &dl) != ESP_OK) ostatniaWersja[0] = 0;
    nvs_close(h);
  }
  memset(&rtcPanika, 0, sizeof rtcPanika);

  memset(&rtc, 0, sizeof rtc);
  rtc.znacznik = ZNACZNIK;
  // czas pracy co 2 s do pamięci RTC, żeby po panice/watchdogu było wiadomo, kiedy padło
  esp_timer_create_args_t a = {};
  a.callback = licznik;
  a.name = "dziennik";
  esp_timer_handle_t t;
  if (esp_timer_create(&a, &t) == ESP_OK) esp_timer_start_periodic(t, 2000000);
}

void powod(const char* opis) {
  strncpy(rtc.powod, opis, sizeof rtc.powod - 1);
  rtc.powod[sizeof rtc.powod - 1] = 0;
  rtc.dzialal_s = esp_timer_get_time() / 1000000;
}

std::string json_panika() {
  if (ostatnia.znacznik != ZNACZNIK) return "null";
  std::string o;
  char b[200];
  // przyczyna może mieć cudzysłowy – zamiana na apostrofy, żeby JSON był poprawny
  char przyczyna[sizeof ostatnia.przyczyna];
  memcpy(przyczyna, ostatnia.przyczyna, sizeof przyczyna);
  przyczyna[sizeof przyczyna - 1] = 0;
  for (char* c = przyczyna; *c; c++)
    if (*c == '"' || *c == '\\' || (unsigned char)*c < 32) *c = '\'';
  snprintf(b, sizeof b,
           "{\"wersja\":\"%s\",\"przyczyna\":\"%s\",\"zadanie\":\"%.15s\",\"rdzen\":%u,\"wyjatek\":%u,"
           "\"dzialal_s\":%u,",
           ostatniaWersja, przyczyna, ostatnia.zadanie, ostatnia.rdzen, ostatnia.wyjatek, (unsigned)ostatnia.dzialal_s);
  o = b;
  snprintf(b, sizeof b, "\"wolna_wewn\":%u,\"min_wewn\":%u,\"wolny_psram\":%u,\"pc\":\"",
           (unsigned)ostatnia.wolna_wewn, (unsigned)ostatnia.min_wewn, (unsigned)ostatnia.wolny_psram);
  o += b;
  for (int i = 0; i < ostatnia.ile && i < GLEBOKOSC; i++) {
    snprintf(b, sizeof b, "%s0x%08lx", i ? " " : "", (unsigned long)ostatnia.pc[i]);
    o += b;
  }
  return o + "\"}";
}

std::string json() {
  std::string o = "[";
  for (int i = 0; i < WPISOW; i++) {
    const Wpis& w = wpisy[i];
    if (!w.przyczyna) break;
    char b[160];
    snprintf(b, sizeof b, "%s{\"przyczyna\":\"%s\",\"powod\":\"%s\",\"dzialal_s\":%u}", i ? "," : "", nazwa(w.przyczyna),
             w.powod, (unsigned)w.dzialal_s);
    o += b;
  }
  return o + "]";
}

}  // namespace dziennik
