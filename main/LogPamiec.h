#pragma once
// Komunikaty cspot/bell (BELL_LOG, CSPOT_LOG): jak dotąd na port szeregowy, a ostatnie linie także w pamięci,
// do podglądu przez /api/log – gdy obudowa jest zamknięta i kabla USB nie ma.
#include <string>

namespace log_pamiec {

void start();             // zamiast bell::setDefaultLogger()
std::string json();       // ["linia", ...] od najstarszej

}  // namespace log_pamiec
