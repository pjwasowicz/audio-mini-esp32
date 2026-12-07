#include "LogPamiec.h"

#include <cstdarg>
#include <cstdio>
#include <deque>
#include <mutex>

#include "BellLogger.h"
#include "esp_timer.h"
#include "nlohmann/json.hpp"

namespace log_pamiec {

static constexpr size_t LINII = 100;
static std::mutex mtx;
static std::deque<std::string> linie;

class LoggerZPamiecia : public bell::AbstractLogger {
 public:
  void debug(std::string plik, int linia, std::string, const char* format, ...) override {
    va_list a;
    va_start(a, format);
    zapisz('D', plik, linia, format, a);
    va_end(a);
  }
  void error(std::string plik, int linia, std::string, const char* format, ...) override {
    va_list a;
    va_start(a, format);
    zapisz('E', plik, linia, format, a);
    va_end(a);
  }
  void info(std::string plik, int linia, std::string, const char* format, ...) override {
    va_list a;
    va_start(a, format);
    zapisz('I', plik, linia, format, a);
    va_end(a);
  }

 private:
  static void zapisz(char poziom, const std::string& plik, int linia, const char* format, va_list a) {
    char tresc[200];
    vsnprintf(tresc, sizeof tresc, format, a);
    size_t ukosnik = plik.find_last_of('/');
    std::string krotki = ukosnik == std::string::npos ? plik : plik.substr(ukosnik + 1);
    char b[280];
    snprintf(b, sizeof b, "%lld %c %s:%d: %s", (long long)(esp_timer_get_time() / 1000000), poziom,
             krotki.c_str(), linia, tresc);
    printf("%s\n", b);
    std::lock_guard<std::mutex> l(mtx);
    linie.emplace_back(b);
    if (linie.size() > LINII) linie.pop_front();
  }
};

void start() { bell::bellGlobalLogger = new LoggerZPamiecia(); }

std::string json() {
  std::lock_guard<std::mutex> l(mtx);
  nlohmann::json j = nlohmann::json::array();
  for (auto& s : linie) j.push_back(s);
  return j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

}  // namespace log_pamiec
