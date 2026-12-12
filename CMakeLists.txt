cmake_minimum_required(VERSION 3.16)
# cspot i jego biblioteki deklarują stare wersje CMake (<3.5), których CMake 4 już nie przyjmuje
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

# ustawienia: sdkconfig.defaults + sdkconfig.local (Wi-Fi, nie trafia do repozytorium)
set(SDKCONFIG_DEFAULTS "sdkconfig.defaults")
# AUDIO_WYDANIE=1 (make wydanie): obraz do publikacji bez sieci Wi-Fi z sdkconfig.local – sieć z menu CONF
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.local" AND NOT DEFINED ENV{AUDIO_WYDANIE})
    list(APPEND SDKCONFIG_DEFAULTS "sdkconfig.local")
endif()

# numer wersji programu (wyświetlacz po starcie, /api/system): przy każdej zmianie +0.1
set(PROJECT_VER "3.9")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(audioesp)
