// AudioESP – „Audio mini” na ESP32-DevKitC-VIE: Spotify Connect (cspot) + PT2258 + przekaźniki wejść + wyświetlacz 14-seg + gałka
// + panel WWW. Odpowiednik programów z Raspberry Pi (AudioMini/pi).
//
// Spotify: urządzenie ogłasza się w sieci (zeroconf, _spotify-connect._tcp) – każdy telefon w sieci może się
// połączyć ze swoim kontem Premium. Dane logowania (token od Spotify, nie hasło) są zapisywane we flash,
// więc po włączeniu ESP32 łączy się samo i „Audio mini” od razu jest na liście urządzeń. Połączenie z innego
// konta zapisuje nowe dane i restartuje program (2–3 s), jak przełączenie konta w go-librespot.
#include <MDNSService.h>

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <AccessKeyFetcher.h>
#include <CSpotContext.h>
#include <LoginBlob.h>
#include <SpircHandler.h>

#include "BellHTTPServer.h"
#include "BellUtils.h"
#include "Logger.h"
#include "civetweb.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "mdns.h"
#include "sdkconfig.h"

#include "Aktualizacja.h"
#include "Dziennik.h"
#include "I2SAudioSink.h"
#include "Konfiguracja.h"
#include "LogPamiec.h"
#include "Panel.h"
#include "SpotifyPlayer.h"
#include "Sprzet.h"
#include "Sterownik.h"
#include "Ustawienia.h"

static const char* TAG = "audioesp";

extern "C" {
void app_main(void);
}

static int64_t teraz_ms() { return esp_timer_get_time() / 1000; }

// Ciche wznowienie: restart programu z zamrożonymi przekaźnikami; po starcie PT2258 dostaje te same ustawienia
// bez czyszczenia rejestrów, a Spotify łączy się zapamiętanym kontem – w głośnikach nic nie stuka.
static void wznow(const char* powod) {
  ESP_LOGW(TAG, "wznowienie: %s", powod);
  dziennik::powod(powod);
  sterownik::stan_sieci("wznawiam...");
  vTaskDelay(pdMS_TO_TICKS(300));
  sprzet::zamroz();
  esp_restart();
}

// ── Wi-Fi ────────────────────────────────────────────────────────────────────────────────────────────
// Po zerwaniu (restart routera, zakłócenia) ponawianie bez końca, z przerwą 1 s, 2 s, 4 s … do 30 s.
static EventGroupHandle_t wifiEvents;
static constexpr int WIFI_CONNECTED_BIT = BIT0;
static esp_timer_handle_t wifiPonow = nullptr;
static int wifiPrzerwa_ms = 1000;
static std::atomic<int64_t> wifiZerwaneOd{0};     // 0 = połączone
static std::atomic<bool> wifiPoAwarii{false};     // po powrocie sieci trzeba odnowić sesję Spotify

static void wifiEventHandler(void*, esp_event_base_t base, int32_t id, void* data) {
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
    esp_wifi_connect();
  } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    xEventGroupClearBits(wifiEvents, WIFI_CONNECTED_BIT);
    if (!wifiZerwaneOd) wifiZerwaneOd = teraz_ms();
    auto* d = (wifi_event_sta_disconnected_t*)data;
    ESP_LOGW(TAG, "Wi-Fi rozłączone: powód %d (%s), punkt %02x:%02x:%02x:%02x:%02x:%02x, sygnał %d dBm; ponowię za %d ms",
             d->reason, esp_err_to_name(d->reason), d->bssid[0], d->bssid[1], d->bssid[2], d->bssid[3], d->bssid[4],
             d->bssid[5], d->rssi, wifiPrzerwa_ms);
    sterownik::stan_sieci("brak Wi-Fi...");
    if (d->reason == WIFI_REASON_AUTH_FAIL || d->reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
        d->reason == WIFI_REASON_HANDSHAKE_TIMEOUT || d->reason == WIFI_REASON_MIC_FAILURE)
      sterownik::blad_wifi("BAD WIFI PASSWORD");
    else if (d->reason == WIFI_REASON_NO_AP_FOUND)
      sterownik::blad_wifi("NO NETWORK");
    else
      sterownik::blad_wifi("NO WIFI");
    esp_timer_start_once(wifiPonow, (uint64_t)wifiPrzerwa_ms * 1000);
    wifiPrzerwa_ms = std::min(wifiPrzerwa_ms * 2, 30000);
  } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    xEventGroupSetBits(wifiEvents, WIFI_CONNECTED_BIT);
    wifiPrzerwa_ms = 1000;
    if (wifiZerwaneOd && teraz_ms() - wifiZerwaneOd > 5000) wifiPoAwarii = true;   // dłuższa przerwa
    wifiZerwaneOd = 0;
    sterownik::blad_wifi("");
    sterownik::stan_sieci("czekam na Spotify");
  }
}

static void wifiConnect() {
  wifiEvents = xEventGroupCreate();
  esp_timer_create_args_t t = {};
  t.callback = [](void*) { esp_wifi_connect(); };
  t.name = "wifi_ponow";
  ESP_ERROR_CHECK(esp_timer_create(&t, &wifiPonow));
  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  esp_netif_t* sta = esp_netif_create_default_wifi_sta();
  esp_netif_set_hostname(sta, CONFIG_AUDIO_HOSTNAME);

  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&cfg));
  ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifiEventHandler, nullptr));
  ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifiEventHandler, nullptr));

  // sieć z trybu konfiguracji (menu „CONF”) ma pierwszeństwo przed ustawieniami z kompilacji
  std::string ssid, haslo;
  if (!ustawienia::wifi(ssid, haslo)) {
    ssid = CONFIG_AUDIO_WIFI_SSID;
    haslo = CONFIG_AUDIO_WIFI_PASSWORD;
  }
  wifi_config_t wifiCfg = {};
  strlcpy((char*)wifiCfg.sta.ssid, ssid.c_str(), sizeof(wifiCfg.sta.ssid));
  strlcpy((char*)wifiCfg.sta.password, haslo.c_str(), sizeof(wifiCfg.sta.password));
  ESP_LOGI(TAG, "Wi-Fi: sieć %s", ssid.c_str());
  ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifiCfg));
  ESP_ERROR_CHECK(esp_wifi_start());
  esp_wifi_set_ps(WIFI_PS_NONE);          // bez oszczędzania energii – stabilny strumień (lekcja z RT5370 na Pi)

  sterownik::stan_sieci("łączę z Wi-Fi...");
  xEventGroupWaitBits(wifiEvents, WIFI_CONNECTED_BIT, pdFALSE, pdTRUE, portMAX_DELAY);
}

// zegar z internetu, strefa Polski (CET/CEST)
static void czas() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
  esp_netif_sntp_init(&cfg);
}

// ── Spotify ──────────────────────────────────────────────────────────────────────────────────────────
static std::atomic<bool> sesjaAktywna = false;
static std::atomic<int64_t> ostatniPakiet{0};
// „ping” stanu do Spotify (SpircHandler::ping): po getInfo z telefonu i co PING_MS w trakcie sesji
static std::atomic<bool> pingSpotify{false};
static int64_t ostatniPing = 0;
static constexpr int64_t PING_MS = 15000;
static constexpr int64_t CISZA_MS = 30000;       // tyle po przekroczeniu limitu pingów cspot (2 min + 5 s)

// Zapis do flash z wątku serwera WWW (stos w PSRAM) kończy się wywrotką – zapis robi to zadanie
// (stos w pamięci wewnętrznej), potem restart.
static std::string loginDoZapisu;
static int64_t sesjaOd = 0;   // chwila startu sesji (ms), do rozróżnienia błędu tuż po starcie

// dane z telefonu (zeroconf) zapisane do NVS przed restartem: znacznik "zeroconf", żeby po udanym
// logowaniu do AP zapisać dane z APWelcome – jak go-librespot, który zapisuje je tylko po logowaniu z telefonu
static std::string zDanychTelefonu(const std::string& json) {
  auto j = nlohmann::json::parse(json);
  j["zeroconf"] = true;
  return j.dump();
}

// stan logowania dla zeroconf (jak w go-librespot): aktywny użytkownik w getInfo, konto w trakcie logowania
static std::mutex zeroconfMtx;
static std::string aktywnyUzytkownik;
static std::string logujacySie;
static const char* ODPOWIEDZ_OK = R"({"status":101,"statusString":"OK","spotifyError":0})";

static void restartZa(int ms) {
  xTaskCreate(
      [](void* a) {
        vTaskDelay(pdMS_TO_TICKS((int)(intptr_t)a));
        ustawienia::zapisz_login(loginDoZapisu);
        wznow("logowanie z innego konta");
      },
      "restart", 4096, (void*)(intptr_t)ms, 5, nullptr);
}

// Polecenia do Spotify (pauza, utwór, głośność) z gałki, pilota i WWW: cspot nie jest odporny na wywołania
// z kilku wątków (MercurySession bez blokad), więc wykonuje je dopiero wątek cspot między pakietami.
static std::mutex poleceniaMtx;
static std::vector<std::function<void()>> polecenia;

static void doSpotify(std::function<void()> f) {
  std::lock_guard<std::mutex> l(poleceniaMtx);
  if (polecenia.size() < 16) polecenia.push_back(std::move(f));
}

static void wykonajPolecenia() {
  std::vector<std::function<void()>> teraz;
  {
    std::lock_guard<std::mutex> l(poleceniaMtx);
    teraz.swap(polecenia);
  }
  for (auto& f : teraz) f();
}

// Strażnik sesji: połączenie TCP po restarcie routera potrafi „wisieć” bez błędu – wtedy brak pingów od
// serwera; po dłuższej przerwie Wi-Fi też łączymy od nowa (dopiero gdy sieć wróciła).
static void straznik(void*) {
  while (true) {
    vTaskDelay(pdMS_TO_TICKS(5000));
    if (!sesjaAktywna || wifiZerwaneOd) continue;
    if (wifiPoAwarii) wznow("Wi-Fi wróciło po przerwie");
    if (teraz_ms() - ostatniPakiet > CISZA_MS) wznow("brak sygnału od serwera Spotify");
    if (cspot::daneLogowaniaOdrzucone) {
      // jak go-librespot: danych nie kasujemy. Długo działająca sesja – łączymy od nowa zapisanymi danymi
      // (nowe dane z AP, nowy login5). Tuż po starcie – zapisane dane nie działają: urządzenie zostaje bez
      // aktywnego użytkownika i czeka na wybór w telefonie (addUser zastąpi dane i zrestartuje).
      cspot::daneLogowaniaOdrzucone = false;
      if (teraz_ms() - sesjaOd > 120000) {
        wznow("login5 odrzucił dane sesji");
      } else {
        // jak go-librespot (błąd przy starcie kończy sesję): restart bez sesji – urządzenie widoczne tylko
        // lokalnie, bez użytkownika, więc telefon przy wyborze wyśle nowe dane (addUser). Dane zostają w NVS.
        BELL_LOG(error, "cspot", "login5 odrzuca zapisane dane - restart bez sesji, wybierz urządzenie w telefonie");
        ustawienia::zapisz_liczbe("bez_sesji", 1);
        wznow("login5 odrzuca dane - czekam na telefon");
      }
    }
  }
}

class CSpotTask {
 public:
  static void entry(void*) {
    CSpotTask().runTask();
    vTaskDelete(nullptr);
  }

  void runTask() {
    mdns_init();
    mdns_hostname_set(CONFIG_AUDIO_HOSTNAME);
    mdns_instance_name_set(CONFIG_AUDIO_DEVICE_NAME);
    std::atomic<bool> gotBlob = false;
    static bool zTelefonu = false;   // bieżące dane przyszły z telefonu (zeroconf), nie z NVS
    auto blob = std::make_shared<cspot::LoginBlob>(CONFIG_AUDIO_DEVICE_NAME);
    blob->setDeviceId(ustawienia::id_urzadzenia(blob->getDeviceId()));   // stały (jak device_id w go-librespot)

    std::shared_ptr<bell::BellHTTPServer> server = std::make_shared<bell::BellHTTPServer>(8080);
    panel::rejestruj(server);
    aktualizacja::rejestruj(server);   // wgrywanie programu przez Wi-Fi (make ota)
    mdns_service_add(CONFIG_AUDIO_DEVICE_NAME, "_http", "_tcp", 8080, nullptr, 0);

    // Zeroconf jak w librespot / go-librespot: getInfo z aktywnym użytkownikiem, addUser z kodami HTTP
    // 400 (zła suma kontrolna), 403 (trwa logowanie innego konta), 500 (brak pól, zły base64).
    auto info = [blob]() {
      // pola jak w librespot (Rust): wersja 2.7.1, scope i resolverVersion z cspot; aktywny użytkownik
      // w activeUser, availability puste
      auto j = nlohmann::json::parse(blob->buildZeroconfInfo());
      j["availability"] = "";
      // jak go-librespot: telefon tworzy dane logowania dla tego client_id; bez niego login5 (keymaster) je odrzuca
      j["clientID"] = "65b708073fc0480ea92a077233ca87bd";
      // pozostałe pola jak w go-librespot (zeroconf/json.go)
      j["version"] = "2.9.0";
      j["resolverVersion"] = "1";
      j["scope"] = "streaming";
      j["supported_capabilities"] = 1;
      std::lock_guard<std::mutex> l(zeroconfMtx);
      j["activeUser"] = aktywnyUzytkownik;
      return j.dump();
    };
    server->registerGet("/spotify_info", [server, info](struct mg_connection* conn) {
      BELL_LOG(info, "cspot", "zeroconf getInfo od %s", mg_get_request_info(conn)->remote_addr);
      if (sesjaAktywna) pingSpotify = true;   // telefon sprawdza urządzenie – od razu świeży stan
      return server->makeJsonResponse(info());
    });
    server->registerPost("/spotify_info", [server, blob, info, &gotBlob](struct mg_connection* conn) {
      std::string body;
      auto requestInfo = mg_get_request_info(conn);
      if (requestInfo->content_length > 0) {
        size_t total = requestInfo->content_length;
        body.resize(total);
        size_t got = 0;
        while (got < total) {
          int n = mg_read(conn, body.data() + got, total - got);
          if (n <= 0) break;
          got += n;
        }
        body.resize(got);
      }
      mg_header hd[16];
      int num = body.empty() ? 0 : mg_split_form_urlencoded(body.data(), hd, 16);
      std::map<std::string, std::string> queryMap;
      for (int i = 0; i < num; i++) queryMap[hd[i].name] = hd[i].value;

      const std::string& akcja = queryMap["action"];
      BELL_LOG(info, "cspot", "zeroconf %s od %s", akcja.c_str(), requestInfo->remote_addr);
      if (akcja == "getInfo") return server->makeJsonResponse(info());
      if (akcja != "addUser") return server->makeJsonResponse("{}", 400);
      for (const char* pole : {"userName", "blob", "clientKey", "deviceName"})
        if (queryMap[pole].empty()) {
          BELL_LOG(error, "cspot", "Logowanie: brak pola %s", pole);
          return server->makeJsonResponse("{}", 500);
        }
      const std::string uzytkownik = queryMap["userName"];
      {
        std::lock_guard<std::mutex> l(zeroconfMtx);
        if (logujacySie == uzytkownik) return server->makeJsonResponse(ODPOWIEDZ_OK);   // powtórzone żądanie
        if (!logujacySie.empty()) return server->makeJsonResponse("{}", 403);            // trwa logowanie innego konta
        logujacySie = uzytkownik;
      }
      try {
        // logowanie z telefonu (dowolne konto, także to samo co teraz – jak w librespot sesja zaczyna się
        // od nowa): odszyfrowanie tym samym obiektem, którego klucz publiczny poszedł w getInfo
        blob->loadZeroconfQuery(queryMap);
      } catch (const std::exception& e) {
        BELL_LOG(error, "cspot", "Logowanie nieudane: %s", e.what());
        {
          std::lock_guard<std::mutex> l(zeroconfMtx);
          logujacySie.clear();
        }
        bool zlaSuma = std::string(e.what()).find("MAC") != std::string::npos;
        return server->makeJsonResponse("{}", zlaSuma ? 400 : 500);
      }
      BELL_LOG(info, "cspot", "Logowanie z telefonu: %s", uzytkownik.c_str());
      if (sesjaAktywna) {
        {
          std::lock_guard<std::mutex> l(zeroconfMtx);
          aktywnyUzytkownik.clear();
        }
        loginDoZapisu = zDanychTelefonu(blob->toJson());  // nowa sesja: zapis i restart po odpowiedzi
        restartZa(800);
      } else {
        zTelefonu = true;
        gotBlob = true;
      }
      return server->makeJsonResponse(ODPOWIEDZ_OK);
    });
    bell::MDNSService::registerService(blob->getDeviceName(), "_spotify-connect", "_tcp", "", 8080,
                                       {{"CPath", "/spotify_info"}, {"VERSION", "1.0"}, {"Stack", "SP"}});

    // zapamiętane logowanie: od razu, bez czekania na telefon
    std::string zapisany = ustawienia::login();
    if (ustawienia::liczba("bez_sesji", 0) == 1) {
      // poprzednia sesja: login5 odrzucił zapisane dane – tym razem bez nich, czekamy na telefon (jednorazowo)
      ustawienia::zapisz_liczbe("bez_sesji", 0);
      zapisany.clear();
      sterownik::stan_sieci("wybierz w Spotify");
      BELL_LOG(info, "cspot", "Start bez sesji - czekam na wybór urządzenia w telefonie");
    }
    if (!zapisany.empty()) {
      try {
        blob->loadJson(zapisany);
        zTelefonu = nlohmann::json::parse(zapisany).value("zeroconf", false);
        {
          std::lock_guard<std::mutex> l(zeroconfMtx);
          logujacySie = blob->getUserName();   // telefon z tym samym kontem nie przerywa logowania
        }
        gotBlob = true;
        BELL_LOG(info, "cspot", "Zapamiętane logowanie: %s", blob->getUserName().c_str());
      } catch (const std::exception& e) {
        BELL_LOG(error, "cspot", "Zapisane dane logowania nieczytelne: %s", e.what());
      }
    }

    while (!gotBlob) {
      BELL_SLEEP_MS(1000);
    }
    if (heap_caps_get_total_size(MALLOC_CAP_SPIRAM) == 0) {
      // płytka bez PSRAM (np. WROOM-32): cspot nie zmieści się w pamięci – panel i Wi-Fi działają dalej
      BELL_LOG(error, "cspot", "Brak PSRAM - Spotify wyłączony (potrzebny moduł WROVER)");
      sterownik::stan_sieci("brak PSRAM");
      while (true) BELL_SLEEP_MS(60000);
    }

    auto ctx = cspot::Context::createFromBlob(blob);
    bool connected = false;
    for (int attempt = 0; attempt < 5 && !connected; attempt++) {
      try {
        ctx->session->connectWithRandomAp();
        connected = true;
      } catch (const std::exception& e) {
        BELL_LOG(error, "cspot", "Brak połączenia z serwerem Spotify (%d): %s", attempt, e.what());
        BELL_SLEEP_MS(2000);
      }
    }
    if (!connected) {
      sterownik::stan_sieci("brak Spotify...");
      BELL_SLEEP_MS(10000);
      wznow("brak połączenia z serwerem Spotify");
    }
    try {
      ctx->config.authData = ctx->session->authenticate(blob);
    } catch (const std::exception& e) {
      BELL_LOG(error, "cspot", "Logowanie odrzucone: %s", e.what());
    }
    if (ctx->config.authData.empty()) {
      // jak go-librespot: zapisanych danych nie kasujemy; czekamy na wybór urządzenia w telefonie,
      // nowe dane zastępują stare i program startuje od nowa
      BELL_LOG(error, "cspot", "Serwer odrzucił logowanie - wybierz urządzenie w telefonie");
      sterownik::stan_sieci("wybierz w Spotify");
      {
        std::lock_guard<std::mutex> l(zeroconfMtx);
        logujacySie.clear();
        aktywnyUzytkownik.clear();
      }
      gotBlob = false;
      while (!gotBlob) BELL_SLEEP_MS(500);
      loginDoZapisu = zDanychTelefonu(blob->toJson());
      restartZa(800);
      while (true) BELL_SLEEP_MS(1000);
    }
    // jak go-librespot: nazwa kanoniczna z APWelcome; dane zapisujemy tylko po logowaniu z telefonu
    // (APWelcome.reusable_auth_credentials), przy zapisanych danych zostają te same
    cspot::nazwaLogowania = blob->getUserName();          // diagnostyka /api/token
    cspot::typDanychTelefonu = (int)blob->authType;
    cspot::typDanychAp = ctx->session->reusableType;
    if (!ctx->session->canonicalUsername.empty()) ctx->config.username = ctx->session->canonicalUsername;
    if (zTelefonu) {
      blob->authType = 1;                 // AUTHENTICATION_STORED_SPOTIFY_CREDENTIALS
      blob->authData = ctx->config.authData;
      ustawienia::zapisz_login(nlohmann::json{{"username", ctx->config.username},
                                              {"authType", 1},
                                              {"authData", nlohmann::json::parse(blob->toJson())["authData"]}}
                                   .dump());
      BELL_LOG(info, "cspot", "Zapisano dane logowania z telefonu (%s)", ctx->config.username.c_str());
    }
    {
      std::lock_guard<std::mutex> l(zeroconfMtx);
      logujacySie.clear();
      aktywnyUzytkownik = ctx->config.username;
    }

    auto handler = std::make_shared<cspot::SpircHandler>(ctx);
    ctx->session->startTask();
    auto sink = std::make_unique<I2SAudioSink>(CONFIG_PIN_I2S_BCK, CONFIG_PIN_I2S_LRCK, CONFIG_PIN_I2S_DIN);
    auto player = std::make_shared<SpotifyPlayer>(std::move(sink), handler);
    ostatniPakiet = teraz_ms();
    wifiPoAwarii = false;
    sesjaAktywna = true;
    sesjaOd = teraz_ms();
    xTaskCreate(straznik, "straznik", 3072, nullptr, 4, nullptr);

    sterownik::Spotify s;
    s.pauza = [handler](bool p) { doSpotify([handler, p] { handler->setPause(p); }); };
    s.nastepny = [handler]() { doSpotify([handler] { handler->nextSong(); }); };
    s.poprzedni = [handler]() { doSpotify([handler] { handler->previousSong(); }); };
    s.glosnosc = [handler](int v) { doSpotify([handler, v] { handler->setRemoteVolume(v); }); };
    sterownik::spotify_polaczony(s);
    sterownik::stan_sieci("Spotify gotowy");
    BELL_LOG(info, "cspot", "Spotify połączony jako %s", blob->getUserName().c_str());

    try {
      while (true) {
        ctx->session->handlePacket();     // czeka na pakiet najwyżej 200 ms
        if (!ctx->session->triggerTimeout()) ostatniPakiet = teraz_ms();   // serwer pinguje co 2 min
        wykonajPolecenia();
        cspot::obsluzWymuszenieTokenu();  // /api/token POST: odnowienie tokenu na tym wątku (duży stos)
        if (pingSpotify.exchange(false) || teraz_ms() - ostatniPing > PING_MS) {
          ostatniPing = teraz_ms();
          handler->ping();
        }
      }
    } catch (const std::exception& e) {
      BELL_LOG(error, "cspot", "Sesja przerwana: %s", e.what());
    }
    // zerwane połączenie z serwerem: restart, po starcie zapamiętane logowanie łączy od nowa
    // poczekaj na Wi-Fi (jeśli właśnie zniknęło), potem połącz od nowa
    xEventGroupWaitBits(wifiEvents, WIFI_CONNECTED_BIT, pdFALSE, pdTRUE, portMAX_DELAY);
    BELL_SLEEP_MS(2000);
    wznow("sesja Spotify przerwana");
  }
};

void app_main(void) {
  ustawienia::init();
  dziennik::start();
  sterownik::init();                      // przekaźniki, PT2258, wyświetlacz i gałka działają też bez sieci
  sterownik::na_konfiguracje([] {
    ustawienia::ustaw_tryb_konfig();
    wznow("konfiguracja Wi-Fi z menu");
  });
  if (ustawienia::tryb_konfig()) konfiguracja::uruchom();   // nie wraca: restart po zapisie albo 5 min

  wifiConnect();
  ESP_LOGI(TAG, "Wi-Fi połączone");
  czas();

  log_pamiec::start();                    // komunikaty cspot także do /api/log
  if (heap_caps_get_total_size(MALLOC_CAP_SPIRAM) > 0) {
    xTaskCreatePinnedToCoreWithCaps(CSpotTask::entry, "cspot", 32 * 1024, nullptr, 5, nullptr, 1,
                                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  } else {
    ESP_LOGW(TAG, "brak PSRAM: tylko Wi-Fi, panel WWW i ogłaszanie w sieci");
    xTaskCreatePinnedToCore(CSpotTask::entry, "cspot", 16 * 1024, nullptr, 5, nullptr, 1);
  }
  vTaskSuspend(nullptr);
}
