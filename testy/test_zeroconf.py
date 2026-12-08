#!/usr/bin/env python3
"""Testy logowania zeroconf AudioESP (zgodność z librespot / go-librespot).

Uruchomienie:  python3 testy/test_zeroconf.py [ADRES]   (domyślnie 192.168.1.130)

Testy nie logują żadnego konta: addUser dostaje celowo złe dane, więc aktualna sesja Spotify
zostaje nietknięta. Sprawdzają odpowiedź getInfo, kody HTTP błędów, zwolnienie blokady logowania
po błędzie i wpisy TXT w mDNS.
"""
import base64
import json
import os
import re
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request

ADRES = sys.argv[1] if len(sys.argv) > 1 else "192.168.1.130"
URL = f"http://{ADRES}:8080/spotify_info"
NAZWA = "Audio mini"

POLA_LIBRESPOT = {
    "status", "statusString", "spotifyError", "version", "libraryVersion", "accountReq",
    "brandDisplayName", "modelDisplayName", "voiceSupport", "availability", "productID",
    "tokenType", "groupStatus", "resolverVersion", "scope",
    "deviceID", "remoteName", "publicKey", "deviceType", "activeUser",
}

wyniki = []


def zapytanie(metoda, dane=None):
    body = urllib.parse.urlencode(dane).encode() if dane is not None else None
    req = urllib.request.Request(URL, data=body, method=metoda)
    if body is not None:
        req.add_header("Content-Type", "application/x-www-form-urlencoded")
    try:
        with urllib.request.urlopen(req, timeout=10) as r:
            return r.status, r.read().decode()
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode()


def test(nazwa, warunek, szczegoly=""):
    wyniki.append(warunek)
    print(f"[{'OK ' if warunek else 'BŁĄD'}] {nazwa}" + (f"  ({szczegoly})" if szczegoly and not warunek else ""))


def b64(n):
    return base64.b64encode(os.urandom(n)).decode()


def zly_adduser(uzytkownik, blob_bajty=100):
    return {"action": "addUser", "userName": uzytkownik, "blob": b64(blob_bajty),
            "clientKey": b64(96), "deviceName": "test"}


# 1. getInfo przez GET
kod, tekst = zapytanie("GET")
test("GET getInfo: HTTP 200", kod == 200, kod)
info = json.loads(tekst)
brak = POLA_LIBRESPOT - info.keys()
test("getInfo ma wszystkie pola librespot", not brak, brak)
test("status 101 / OK / spotifyError 0",
     (info.get("status"), info.get("statusString"), info.get("spotifyError")) == (101, "OK", 0))
test("version 2.9.0, resolverVersion 1, scope streaming (jak go-librespot)",
     (info.get("version"), info.get("resolverVersion"), info.get("scope")) == ("2.9.0", "1", "streaming"))
test("supported_capabilities = 1", info.get("supported_capabilities") == 1)
test("availability puste", info.get("availability") == "", info.get("availability"))
test("clientID keymaster (jak go-librespot; bez niego login5 odrzuca dane z telefonu)",
     info.get("clientID") == "65b708073fc0480ea92a077233ca87bd", info.get("clientID"))
test("deviceID: 40 znaków hex", re.fullmatch(r"[0-9a-f]{40}", info.get("deviceID", "")) is not None,
     info.get("deviceID"))
test("publicKey: 96 bajtów (DH 768 bit)", len(base64.b64decode(info.get("publicKey", ""))) == 96)

with urllib.request.urlopen(f"http://{ADRES}:8080/api/system", timeout=10) as r:
    system = json.load(r)
if system.get("spotify"):
    test("activeUser = zalogowane konto (sesja aktywna)", info.get("activeUser") != "", info.get("activeUser"))
else:
    test("activeUser puste (brak sesji)", info.get("activeUser") == "", info.get("activeUser"))

# token login5 (potrzebny do pobierania utworów) pobrany z tym identyfikatorem
if system.get("spotify"):
    with urllib.request.urlopen(f"http://{ADRES}:8080/api/log", timeout=10) as r:
        log = json.load(r)
    tokeny = [l for l in log if "Access token sucessfully fetched" in l or "login5: błąd" in l
              or "Failed to fetch access token" in l]
    if tokeny:
        test("token login5 pobrany (utwory mogą grać)", "sucessfully" in tokeny[-1], tokeny[-1])
    elif system.get("bufor", 0) > 0:
        # wpis o tokenie wypadł już z krótkiego logu; dane w buforze = utwór pobrany z CDN (wymaga tokenu)
        test("token login5 działa (bufor odtwarzania pełni się)", True)
    else:
        print("[--- ] token login5: brak wpisu w logu i nic nie gra - nie sprawdzono")

# 2. getInfo przez POST action=getInfo: ten sam klucz i identyfikator
kod, tekst = zapytanie("POST", {"action": "getInfo"})
info2 = json.loads(tekst) if kod == 200 else {}
test("POST action=getInfo: HTTP 200", kod == 200, kod)
test("deviceID i publicKey bez zmian między zapytaniami",
     (info2.get("deviceID"), info2.get("publicKey")) == (info["deviceID"], info["publicKey"]))

# 3. nieznana albo brak akcji
test("POST nieznana akcja: HTTP 400", zapytanie("POST", {"action": "cosInnego"})[0] == 400)
test("POST bez akcji: HTTP 400", zapytanie("POST", {"foo": "bar"})[0] == 400)

# 4. addUser bez wymaganych pól
for pole in ("userName", "blob", "clientKey", "deviceName"):
    dane = zly_adduser("test-zeroconf")
    del dane[pole]
    test(f"addUser bez {pole}: HTTP 500", zapytanie("POST", dane)[0] == 500)

# 5. addUser za krótki blob (< 37 bajtów): HTTP 500, bez wywrotki
test("addUser za krótki blob: HTTP 500", zapytanie("POST", zly_adduser("test-zeroconf", 20))[0] == 500)

# 6. addUser zła suma kontrolna: HTTP 400; drugi raz też 400 (blokada logowania zwolniona, nie 200/403)
test("addUser zła suma kontrolna: HTTP 400", zapytanie("POST", zly_adduser("test-zeroconf"))[0] == 400)
test("po błędzie blokada zwolniona (ponownie 400)", zapytanie("POST", zly_adduser("test-zeroconf"))[0] == 400)
test("inne konto po błędzie: też 400, nie 403", zapytanie("POST", zly_adduser("test-inne"))[0] == 400)

# 7. urządzenie nadal działa i sesja nienaruszona
kod, tekst = zapytanie("GET")
info3 = json.loads(tekst) if kod == 200 else {}
test("po testach getInfo działa, ten sam deviceID", info3.get("deviceID") == info["deviceID"])
test("po testach activeUser bez zmian", info3.get("activeUser") == info.get("activeUser"))
with urllib.request.urlopen(f"http://{ADRES}:8080/api/system", timeout=10) as r:
    system2 = json.load(r)
test("bez restartu w trakcie testów", system2.get("uptime_s", 0) >= system.get("uptime_s", 0),
     f"{system.get('uptime_s')} -> {system2.get('uptime_s')}")

# 8. mDNS: TXT jak w go-librespot (macOS: dns-sd)
try:
    p = subprocess.run(["dns-sd", "-L", NAZWA, "_spotify-connect._tcp", "local."],
                       capture_output=True, text=True, timeout=4)
    wyjscie = p.stdout
except subprocess.TimeoutExpired as e:
    wyjscie = (e.stdout or b"").decode() if isinstance(e.stdout, bytes) else (e.stdout or "")
except FileNotFoundError:
    wyjscie = None
if wyjscie is None:
    print("[--- ] mDNS pominięty (brak dns-sd)")
else:
    test("mDNS: VERSION=1.0, Stack=SP, CPath",
         all(t in wyjscie for t in ("VERSION=1.0", "Stack=SP", "CPath=/spotify_info")), wyjscie.strip()[-200:])

print(f"\n{sum(wyniki)}/{len(wyniki)} testów zaliczonych")
sys.exit(0 if all(wyniki) else 1)
