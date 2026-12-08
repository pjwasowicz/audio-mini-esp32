# Audio mini: a small stereo amplifier with Spotify, on an ESP32

*Polska wersja niżej: [przejdź do opisu po polsku](#audio-mini-mały-wzmacniacz-stereo-ze-spotify-na-esp32).*

![Audio mini with the lid off: amplifier module, power supply, controller board and the front panel display](docs/audio_mini_wnetrze.jpg)

*Audio mini with the lid off: the class-D amplifier module on the left, the 24 V power supply on the
right, the controller board with the ESP32 at the back, and the 14-segment display and volume knob on
the front panel.*

What I wanted was simple: pick up my phone, choose "Audio mini" in Spotify, and hear music from my
speakers. The TV and the turntable had to keep working too, all from one knob and one remote, with no
extra box that needs its own app.

So I built a small amplifier that does it. Inside the aluminium case there's a class-D amplifier module
(HW-576), a 24 V power supply and the controller board from this repository. The controller plays
Spotify, switches between Spotify, TV and the turntable with relays, and sets the volume with an analog
chip, so the TV and records never go through anything digital. The knob, the remote, the Spotify app
and a small web page all control the same volume. Turn the knob and the slider on your phone moves
with it.

It started on a Raspberry Pi. That worked, but a Pi is a whole computer to look after: an SD card, an
operating system, updates, and a slow start. The ESP32 version is ready a few seconds after you switch
it on, needs no looking after, and costs a fraction of the price.

## Using it

You pick "Audio mini" in the Spotify app like any other Connect speaker (you need Premium). Anyone at
home can connect from their own phone and account. After a power cut it remembers the last login and
connects again by itself.

Press play in Spotify and the amplifier switches to Spotify on its own. Switch to TV and Spotify pauses.

The knob, the remote, the phone and the web page all move the same volume. At low volume each click of
the knob is a small 1 dB step, so late-evening listening is easy to set. The shape of the volume curve
can be changed on the web page.

You shouldn't hear a pop when you switch it on or change inputs. The speakers have their own relay and
connect a couple of seconds later, once everything has power, the right input is on and the volume chip
has confirmed its settings twice.

On Spotify, after 30 seconds of silence the speakers disconnect and the display dims to a clock. TV and
the turntable switch off after 3 hours if nobody touches anything; press 2 or 3 on the remote to bring
them back.

The display is four red 14-segment characters, like on an 80s tuner. It shows the time, the scrolling
title and artist, "V 42" while you turn the volume, and the input name. On TV and the turntable a small
dot next to the clock tells you which one is on.

The remote is the cheap 21-button infrared kind: volume, play and pause, next and previous track,
inputs 1, 2 and 3, and mute.

The web page (`http://<device-address>:8080`) shows what's playing with the album cover, the volume,
the inputs, the volume curve and a few numbers about the device, like Wi-Fi signal and version.

To change the Wi-Fi network you don't need a computer: choose "CONF" in the knob menu, connect your
phone to the "Audio mini config" network, pick your home network and type the password.

New firmware goes over Wi-Fi with `make ota`, so the case stays closed.

## Setting it up

### The knob menu

Press the knob once and the display starts blinking the current input. Turn the knob to pick
`SPOT`, ` TV `, `PHON` or `CONF`, then press again to confirm. If you leave it alone for 8 seconds,
the menu closes without changing anything.

### Connecting to your Wi-Fi

You only need to do this once, or when you change your router or password.

1. Press the knob, turn to `CONF` and press again. The box restarts, and the display scrolls
   `WIFI: AUDIO MINI CONFIG 192.168.4.1`. Music stops while it's in this mode, but the inputs and the
   volume still work.
2. On your phone, open the Wi-Fi settings and join the network called **Audio mini config**. It has no
   password.
3. A setup page should open by itself, the same way hotel Wi-Fi login pages do. If it doesn't, open a
   browser and go to `192.168.4.1`.
4. Pick your home network from the list. For a hidden network, choose the last item,
   "Inna (ukryta) sieć…", and type its name in the box that appears.
5. Type your Wi-Fi password in the "Hasło" field and press "Zapisz i połącz". The page is in Polish,
   but those are the only two things to fill in.
6. The box restarts and joins your network. Your phone goes back to your home Wi-Fi on its own.

If nothing is saved within 5 minutes, the box gives up and starts normally with the old settings.

When the box can't reach your network, the display scrolls one of these instead of the clock:

| Message | What it means | What to do |
|---|---|---|
| `BAD WIFI PASSWORD` | the router turned the password down | run `CONF` again and retype it |
| `NO NETWORK` | it can't see a network with that name | check the name, or move the box closer to the router |
| `NO WIFI` | something else, often the router restarting | wait a minute; it keeps trying by itself |

### Connecting Spotify

1. Make sure your phone is on the same Wi-Fi as the box.
2. Open Spotify, start any song, tap the speaker icon at the bottom and choose **Audio mini**.
3. That's it. The box remembers the account and reconnects by itself after a power cut. Someone else at
   home can pick Audio mini from their own phone and account at any time.

### Finding the web page

The web page lives at `http://<device-address>:8080`. The easiest way to find the address is your
router's list of connected devices; the box shows up as `audio-mini`. On a Mac or iPhone,
`http://audio-mini.local:8080` usually works too.

### Settings for people building their own

The device name shown in Spotify, the network name, the pins and the `make ota` password are set at
build time in the "Audio mini (ESP32)" section of `idf.py menuconfig`. The defaults match the board in `pcb/`.

## The hardware

| Part | What it does | Connection |
|---|---|---|
| ESP32-DevKitC-VIE (ESP32-WROVER-IE, 8 MB PSRAM, external antenna) | brain, Wi-Fi, Spotify | (none) |
| PCM5102A DAC module | Spotify audio → analog | I2S: BCK 26, LCK 25, DIN 27 |
| PT2258 | analog volume control | I2C 0x44 (SDA 21, SCL 22) |
| HT16K33 + 4 × 14-segment LED (0.54") | display | I2C 0x70 |
| 3 relays | input selection Spotify / TV / Phono | GPIO 19 / 18 / 23 |
| relay | speakers on/off | ZAP1, GPIO 13 |
| VS1838 IR receiver + 21-button NEC remote | remote control | ZAP2, GPIO 5 |
| EC11 rotary encoder with button | volume and menu | A 32, B 33, button 14 |
| spare connector | for future ideas | ZAP3, GPIO 15 |

The KiCad files are in `pcb/`: `input_selector` is the main board (there's a PDF of the schematic too)
and `speaker_delay` is the small speaker relay board. The pictures below are 3D views from KiCad. The
ESP32, the DAC and the power module have no 3D models, so you only see their outlines.

![Main board, 3D render from KiCad](docs/input_selector_3d.png)

| Main board (`input_selector`) | Speaker relay boards (`speaker_delay`) |
|---|---|
| ![Main board, top view](docs/input_selector_gora.png) | ![Speaker relay boards, top view](docs/speaker_delay_gora.png) |

Along the top of the main board are the three input relays, the PT2258 volume chip and two regulators
that make 9 V for the volume chip and 12 V for the relays from the amplifier's 24 V. Along the bottom: the DAC module on the left, the ESP32 in the middle, and on the
right the spot for an LM2596 converter (U4), which I later swapped for a separate 5 V adapter.

### What I learned building it

The ESP32 needs its own 5 V power supply. When it shared power with the audio part, through either a
switching converter or a plain regulator, you could hear Wi-Fi in the speakers as a faint buzz. A
separate 5 V / 2 A adapter made it silent.

The DAC is much louder than the other inputs. The PCM5102A puts out about 2.1 V, several times more
than a TV or a turntable preamp, and Spotify came through far too loud even with the volume chip's
input turned well down. For now the firmware turns Spotify down 10 dB before the DAC and the volume chip
turns that input down another 78 dB. On the next board I'd put two resistors after the DAC to bring it
down to the level of the other inputs.

The relays disturb the wires to the volume chip. A command sent right after a relay clicked sometimes
arrived garbled, and the amplifier suddenly played very loud. Now the firmware sends all volume
settings again, twice, just before the speakers connect.

GPIO 5 is a bad pin for a relay. The ESP32 pulls it high while it starts, so anything on it switches on
before the program runs. The infrared receiver is happy there.

4 MB of flash is tight. With room for two copies of the firmware, needed for updates over Wi-Fi, about
100 KB is left. Next time I'd use the 8 or 16 MB version of the same module.

## Building and flashing

You need [ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/) in `~/esp/esp-idf`. The Makefile
does the rest.

```bash
make            # first run asks for your Wi-Fi, downloads cspot and applies the patches
make flash      # flash over USB (PORT=/dev/cu.usbserial-XXXX if needed)
make ota        # flash over Wi-Fi (ADRES=192.168.1.130 by default)
make monitor    # serial log
make wifi       # change the Wi-Fi network stored at build time
```

Your Wi-Fi name and password stay in `sdkconfig.local`, which isn't in the repository. A network set
from the "CONF" menu wins over it. If you want `make ota` to ask for a password, set
`CONFIG_AUDIO_OTA_HASLO` in `menuconfig`; there's none by default.

The version number is `PROJECT_VER` in `CMakeLists.txt`. The display shows it for a few seconds after
switching on, and it's also in `/api/system`.

### Updating over Wi-Fi

Once the first version is on the board (over USB, with `make flash`), every later update can go over
Wi-Fi. The box can stay closed and connected to the amplifier.

```bash
make ota                          # builds and sends the new firmware to 192.168.1.130
make ota ADRES=192.168.1.57       # if your box has a different address
```

While it uploads, the display counts up (`U 12`, `U 45`, …). When it's done the box restarts by itself
and shows the new version number for a few seconds. Your settings stay as they were: Wi-Fi, the
Spotify login, volume and input. The whole thing takes about half a minute.

The flash holds two copies of the firmware. The new one is written next to the running one, and the box
only switches over once the upload is complete and checked, so a dropped connection halfway through
changes nothing. There's no automatic way back, though: if the new version doesn't start properly, you
need the USB cable again.

### Flashing a ready-made release

If you don't want to build it yourself, download the files from the
[Releases](https://github.com/pjwasowicz/audio-mini-esp32/releases) page. Each release has two:

- `audioesp-X.Y-pelny.bin`: the whole flash image, for the first time, over USB.
- `audioesp-X.Y-ota.bin`: only the program, for updating a box that already runs Audio mini, over Wi-Fi.

The release image has no Wi-Fi network built in. After flashing, set it up from the knob menu
(`CONF`, see "Connecting to your Wi-Fi" above). It needs an ESP32 module with PSRAM (WROVER); on a
WROOM board everything except Spotify works.

**First time, over USB.** The easiest way is in the browser: open
[Espressif's web flasher](https://espressif.github.io/esptool-js/) in Chrome or Edge, click
"Connect", pick the board's serial port, add `audioesp-X.Y-pelny.bin` at address `0x0` and click
"Program". From the command line it's:

```bash
pip install esptool
esptool --chip esp32 --port /dev/cu.usbserial-XXXX --baud 460800 write_flash 0x0 audioesp-X.Y-pelny.bin
```

On Windows the port is something like `COM3`, on Linux `/dev/ttyUSB0`. If the board doesn't respond,
hold the BOOT button while it connects. The full image wipes the saved settings (Wi-Fi, the Spotify
login, volume), so use it only for the first flash or to start from scratch.

**Later updates, over Wi-Fi.** Send the `-ota.bin` file to the box, using its address from your router:

```bash
curl --data-binary @audioesp-X.Y-ota.bin -H "Content-Type: application/octet-stream" \
  http://192.168.1.130:8080/api/aktualizacja
```

The display counts the upload up (`U 12`, `U 45`, …), then the box restarts with the new version and
keeps all its settings. The release image has no update password, so anyone on your home network could
send it a program; if that matters to you, build it yourself with `CONFIG_AUDIO_OTA_HASLO` set.

`SHA256SUMS.txt` holds checksums of the files, if you want to check the download
(`shasum -a 256 -c SHA256SUMS.txt`). To make the release files yourself, run `make wydanie`; they end up
in `wydanie/`.

## Under the hood

The Spotify part isn't mine. It comes from [cspot](https://github.com/feelfreelinux/cspot), an
open-source Spotify client small enough to fit on a chip like the ESP32. The first `make` runs
`setup.sh`, which downloads it and applies my fixes from `patches/`.

Those fixes took most of the time. At first the box would play for a few minutes and then restart on its
own, usually right when I pressed pause or switched to TV. Once I tracked them down, the causes were:

- When you pause, the music fades out over half a second. The fade-out code went one step too far and
  wrote into memory that belonged to something else. That alone explains most of the restarts.
- The audio buffer had its "full" check backwards. When it filled up, bits of sound were cut off and
  the rest slid out of place.
- Every time the connection to Spotify dropped and came back, the part of the program that handles it
  ran out of working memory and crashed.
- The knob, the remote and the web page could all talk to Spotify at the same moment, and the library
  wasn't built for that.
- Right after start, a timer decided Spotify had been silent for ages and hung up.

On a weaker Wi-Fi signal the sound still stuttered. Two changes fixed it: a bigger buffer, now 9 seconds
of music, and switching off a sound-processing step that touched every sample even though it only does
anything during the pause fade-out. The chip was spending a lot of time on it, and decoding barely kept
up.

### Logging in to Spotify and staying connected

In December 2026 the box connected but played nothing, then lost the connection after a few hours, and
later an iPhone kept taking the music back. There were several separate causes. I fixed most of them by
copying what [go-librespot](https://github.com/devgianlu/go-librespot) does, because it is kept up to
date with Spotify's changes and cspot is not.

- **No music at all.** To download a song the box needs a token from Spotify's login5 server. The app ID
  in the code had been changed to a different one, so login5 refused every request. It is back to the
  same ID librespot uses.
- **Saved login stopped working.** The box saved a new copy of its login every time it connected, and
  for a while it also deleted the saved login when something went wrong. Now, like go-librespot, it
  saves the login only once, when you pick the box on your phone, and never deletes it.
- **Music stopped after about 9 hours.** cspot renewed the token with the same login data every time,
  and every 30 minutes because it ignored how long the token was valid. Spotify eventually refused that
  data. Now it renews with the data login5 sends back each time, sends a "client token" header and
  solves login5's small proof-of-work puzzle (hashcash), all like go-librespot. It has since played for
  more than 10 hours without a break. Along the way: the HTTP library sent two `Accept` headers, and
  Spotify's server read the first one and answered with nothing.
- **Picking the box on a phone gave silence.** The phone creates the login data for the app ID that the
  box announces in its local-network answer. Without that field the phone made data for a different app,
  which the Spotify servers half accepted: the box connected, but login5 refused it. The field is back.
  If the saved login stops working, the box now starts without a session, so the phone has to send a
  fresh login instead of just moving the music to a box that can't play.
- **The first song after picking the box was skipped.** The player grabbed the old song a moment before
  the new queue arrived, took it as a failed download and told Spotify the song had ended.
- **An iPhone 16 took the music back when locked.** An iPhone 14 didn't. cspot tells Spotify what the
  device can do: 9 entries, but the count was hard-coded to 8, so the last one, the list of things it can
  play, was always missing. When the screen locks, the newer Spotify app checks the device, decides it
  can't play anything and takes the music back. The same fix is in newer cspot
  ([PR #179](https://github.com/feelfreelinux/cspot/pull/179)).

The box can only be logged in to one Spotify account at a time. When someone else picks it on their
phone, it restarts with their account. That is expected, not a bug.

If you want to poke at it: the web page uses a small JSON API (`/api/status`, `/api/system`,
`/api/wejscie`, `/api/strojenie`, `/api/resety`, `/api/log`, `/api/token`). `/api/resety` lists the last
ten restarts and why they happened. Without it I would not have found the bugs above. `/api/log` shows
the last 100 log lines, and `/api/token` shows the state of the Spotify login (a `POST` to it renews the
token once, for testing).

The full story of each bug, with the code and the fix, is in [docs/cspot-bledy.md](docs/cspot-bledy.md).

Code comments are in Polish.

## License

GPL-3.0 (see `LICENSE`), the same as cspot, which the Spotify part is built on.

---

# Audio mini: mały wzmacniacz stereo ze Spotify, na ESP32

![Audio mini bez pokrywy](docs/audio_mini_wnetrze.jpg)

*Audio mini bez pokrywy: moduł wzmacniacza klasy D z lewej, zasilacz 24 V z prawej, płytka sterownika
z ESP32 z tyłu, a na panelu przednim wyświetlacz 14-segmentowy i gałka głośności.*

Chciałem prostej rzeczy: biorę telefon, wybieram w Spotify „Audio mini” i słyszę muzykę z moich
kolumn. Telewizor i gramofon miały działać dalej, wszystko z jednej gałki i jednego pilota, bez
kolejnego pudełka z osobną aplikacją.

Zbudowałem więc mały wzmacniacz, który to robi. W aluminiowej obudowie jest moduł wzmacniacza klasy D
(HW-576), zasilacz 24 V i płytka sterownika z tego repozytorium. Sterownik gra Spotify, przełącza
przekaźnikami między Spotify, telewizorem i gramofonem, a głośność ustawia analogowym układem, więc
dźwięk z telewizora i z płyt nie przechodzi przez nic cyfrowego. Gałka, pilot, aplikacja Spotify i mała
strona WWW sterują tą samą głośnością. Kręcisz gałką, a suwak w telefonie przesuwa się razem z nią.

Zaczęło się od Raspberry Pi. Działało, ale Pi to cały komputer do pilnowania: karta SD, system,
aktualizacje i długi start. Wersja na ESP32 jest gotowa kilka sekund po włączeniu, nie trzeba się nią
opiekować i kosztuje ułamek ceny.

## Jak się z tego korzysta

„Audio mini” wybierasz w aplikacji Spotify jak każdy inny głośnik Connect (potrzebne jest Premium).
Każdy domownik może się połączyć ze swojego telefonu i konta. Po zaniku prądu urządzenie pamięta
ostatnie logowanie i łączy się samo.

Wciskasz „play” w Spotify i wzmacniacz sam przełącza się na Spotify. Przełączasz na telewizor
i Spotify się pauzuje.

Gałka, pilot, telefon i strona WWW przesuwają tę samą głośność. Przy cichym graniu każdy ząbek gałki to
mały krok o 1 dB, więc wieczorem łatwo trafić w odpowiedni poziom. Kształt krzywej głośności można
zmienić na stronie WWW.

Przy włączaniu i zmianie wejścia nie powinno nic stuknąć. Kolumny mają własny przekaźnik i dołączają
się kilka sekund później, gdy wszystko ma już zasilanie, włączone jest właściwe wejście, a układ
głośności dwa razy potwierdził ustawienia.

Na Spotify po 30 sekundach ciszy kolumny się odłączają, a wyświetlacz przygasa do zegara. Telewizor
i gramofon wyłączają się po 3 godzinach, jeśli nikt niczego nie dotyka; przycisk 2 albo 3 na pilocie
włącza je z powrotem.

Wyświetlacz to cztery czerwone znaki 14-segmentowe, jak w tunerze z lat 80. Pokazuje godzinę,
przewijany tytuł i wykonawcę, „V 42” przy kręceniu głośnością i nazwę wejścia. Na telewizorze
i gramofonie mała kropka przy zegarze mówi, które z nich gra.

Pilot to ten tani, na podczerwień, z 21 przyciskami: głośność, pauza, następny i poprzedni utwór,
wejścia 1, 2 i 3 oraz wyciszenie.

Strona WWW (`http://<adres-urządzenia>:8080`) pokazuje, co gra, razem z okładką, a do tego głośność,
wejścia, krzywą głośności i kilka liczb o urządzeniu, na przykład siłę Wi-Fi i wersję.

Do zmiany sieci Wi-Fi nie potrzeba komputera: w menu gałki wybierasz „CONF”, łączysz telefon z siecią
„Audio mini config”, wybierasz swoją sieć i wpisujesz hasło.

Nowy program idzie przez Wi-Fi poleceniem `make ota`, więc obudowa zostaje zamknięta.

## Pierwsze uruchomienie

### Menu gałki

Wciśnij gałkę raz, a wyświetlacz zacznie migać nazwą obecnego wejścia. Kręć, żeby wybrać `SPOT`,
` TV `, `PHON` albo `CONF`, i wciśnij jeszcze raz, żeby zatwierdzić. Jeśli przez 8 sekund nic nie
ruszysz, menu zamknie się bez zmian.

### Połączenie z Twoim Wi-Fi

Robisz to raz, albo po zmianie routera lub hasła.

1. Wciśnij gałkę, przekręć do `CONF` i wciśnij jeszcze raz. Urządzenie uruchomi się ponownie,
   a wyświetlacz zacznie przewijać `WIFI: AUDIO MINI CONFIG 192.168.4.1`. W tym trybie Spotify nie gra,
   ale wejścia i głośność działają.
2. W telefonie otwórz ustawienia Wi-Fi i połącz się z siecią **Audio mini config**. Nie ma hasła.
3. Strona konfiguracji powinna otworzyć się sama, tak jak strony logowania do Wi-Fi w hotelu. Jeśli się
   nie otworzy, wpisz w przeglądarce `192.168.4.1`.
4. Wybierz swoją sieć z listy. Dla sieci ukrytej wybierz ostatnią pozycję, „Inna (ukryta) sieć…”,
   i wpisz jej nazwę w polu, które się pojawi.
5. Wpisz hasło do Wi-Fi w polu „Hasło” i naciśnij „Zapisz i połącz”.
6. Urządzenie uruchomi się ponownie i połączy z Twoją siecią. Telefon sam wróci do domowego Wi-Fi.

Jeśli przez 5 minut nic nie zapiszesz, urządzenie odpuści i wystartuje normalnie, ze starymi
ustawieniami.

Gdy urządzenie nie może połączyć się z siecią, zamiast zegara przewija jeden z napisów:

| Napis | Co znaczy | Co zrobić |
|---|---|---|
| `BAD WIFI PASSWORD` | router odrzucił hasło | wejdź jeszcze raz w `CONF` i wpisz je ponownie |
| `NO NETWORK` | nie widzi sieci o tej nazwie | sprawdź nazwę albo przestaw urządzenie bliżej routera |
| `NO WIFI` | coś innego, często restart routera | poczekaj chwilę, łączy się samo |

### Połączenie ze Spotify

1. Sprawdź, czy telefon jest w tej samej sieci Wi-Fi co urządzenie.
2. Otwórz Spotify, puść dowolny utwór, dotknij ikony głośnika na dole i wybierz **Audio mini**.
3. To wszystko. Urządzenie zapamięta konto i po zaniku prądu połączy się samo. Inny domownik może
   w każdej chwili wybrać Audio mini ze swojego telefonu i konta.

### Gdzie jest strona WWW

Strona jest pod adresem `http://<adres-urządzenia>:8080`. Najłatwiej znaleźć adres na liście
podłączonych urządzeń w routerze; urządzenie widać tam jako `audio-mini`. Na Macu i iPhonie zwykle
działa też `http://audio-mini.local:8080`.

### Ustawienia dla budujących

Nazwę widoczną w Spotify, nazwę w sieci, piny i hasło do `make ota` ustawia się przed kompilacją
w części „Audio mini (ESP32)” w `idf.py menuconfig`. Domyślne wartości pasują do płytki z `pcb/`.

## Sprzęt

| Element | Do czego | Połączenie |
|---|---|---|
| ESP32-DevKitC-VIE (ESP32-WROVER-IE, 8 MB PSRAM, antena zewnętrzna) | mózg, Wi-Fi, Spotify | (brak) |
| moduł DAC PCM5102A | dźwięk Spotify → analog | I2S: BCK 26, LCK 25, DIN 27 |
| PT2258 | analogowa regulacja głośności | I2C 0x44 (SDA 21, SCL 22) |
| HT16K33 + 4 × LED 14-seg (0,54") | wyświetlacz | I2C 0x70 |
| 3 przekaźniki | wybór wejścia Spotify / TV / Phono | GPIO 19 / 18 / 23 |
| przekaźnik | dołączanie kolumn | ZAP1, GPIO 13 |
| odbiornik IR VS1838 + pilot NEC 21 przycisków | pilot | ZAP2, GPIO 5 |
| enkoder EC11 z przyciskiem | głośność i menu | A 32, B 33, przycisk 14 |
| wolne złącze | na przyszłe pomysły | ZAP3, GPIO 15 |

Pliki KiCad są w `pcb/`: `input_selector` to płyta główna (schemat jest też w PDF), a `speaker_delay`
to mała płytka przekaźnika kolumn. Obrazki niżej to widoki 3D z KiCad. ESP32, DAC i moduł zasilania nie
mają modeli 3D, więc widać tylko ich obrysy.

![Płyta główna, widok 3D z KiCad](docs/input_selector_3d.png)

| Płyta główna (`input_selector`) | Płytki przekaźnika kolumn (`speaker_delay`) |
|---|---|
| ![Płyta główna, widok z góry](docs/input_selector_gora.png) | ![Płytki przekaźnika kolumn, widok z góry](docs/speaker_delay_gora.png) |

U góry płyty głównej są trzy przekaźniki wejść, układ głośności PT2258 i dwa stabilizatory, które
z 24 V wzmacniacza robią 9 V dla układu głośności i 12 V dla przekaźników.
Na dole: moduł DAC z lewej, ESP32 w środku, a z prawej miejsce na przetwornicę LM2596 (U4), którą
później zamieniłem na osobny zasilacz 5 V.

### Czego się nauczyłem przy budowie

ESP32 potrzebuje osobnego zasilacza 5 V. Gdy dzielił zasilanie z częścią audio, czy to przez
przetwornicę, czy przez zwykły stabilizator, Wi-Fi było słychać w kolumnach jako ciche brzęczenie.
Osobny zasilacz 5 V / 2 A dał ciszę.

DAC jest dużo głośniejszy od pozostałych wejść. PCM5102A daje około 2,1 V, kilka razy więcej niż
telewizor czy przedwzmacniacz gramofonowy, i Spotify grało o wiele za głośno, nawet przy mocno
ściszonym wejściu w układzie głośności. Na razie program ścisza Spotify o 10 dB przed DAC, a układ
głośności to wejście jeszcze o 78 dB. W następnej płytce dałbym dwa rezystory za DAC, żeby sprowadzić
go do poziomu pozostałych wejść.

Przekaźniki zakłócają przewody do układu głośności. Polecenie wysłane tuż po kliknięciu przekaźnika
dochodziło czasem przekłamane i wzmacniacz nagle grał bardzo głośno. Teraz program wysyła wszystkie
ustawienia głośności jeszcze raz, dwa razy, tuż przed dołączeniem kolumn.

GPIO 5 to zły pin na przekaźnik. ESP32 przy starcie ustawia na nim stan wysoki, więc to, co jest do
niego podłączone, włącza się, zanim ruszy program. Odbiornikowi podczerwieni to nie przeszkadza.

4 MB pamięci flash to mało. Przy miejscu na dwie kopie programu, potrzebnym do aktualizacji przez
Wi-Fi, zostaje około 100 KB. Następnym razem wziąłbym ten sam moduł w wersji z 8 albo 16 MB.

## Kompilacja i wgrywanie

Potrzebny jest [ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/) w `~/esp/esp-idf`. Resztą
zajmuje się Makefile.

```bash
make            # za pierwszym razem pyta o Wi-Fi, pobiera cspot i nakłada łatki
make flash      # wgranie przez USB (PORT=/dev/cu.usbserial-XXXX, jeśli trzeba)
make ota        # wgranie przez Wi-Fi (domyślnie ADRES=192.168.1.130)
make monitor    # komunikaty z ESP32
make wifi       # zmiana sieci Wi-Fi zapisanej przy kompilacji
```

Nazwa Twojej sieci i hasło zostają w `sdkconfig.local`, którego nie ma w repozytorium. Sieć ustawiona
z menu „CONF” ma przed nią pierwszeństwo. Jeśli chcesz, żeby `make ota` pytało o hasło, ustaw
`CONFIG_AUDIO_OTA_HASLO` w `menuconfig`; domyślnie hasła nie ma.

Numer wersji to `PROJECT_VER` w `CMakeLists.txt`. Wyświetlacz pokazuje go przez kilka sekund po
włączeniu, jest też w `/api/system`.

### Aktualizacja przez Wi-Fi

Gdy pierwsza wersja jest już na płytce (przez USB, `make flash`), każdą następną można wgrać przez
Wi-Fi. Obudowa zostaje zamknięta, a urządzenie podłączone do wzmacniacza.

```bash
make ota                          # kompiluje i wysyła nowy program do 192.168.1.130
make ota ADRES=192.168.1.57       # jeśli Twoje urządzenie ma inny adres
```

W trakcie wysyłania wyświetlacz odlicza (`U 12`, `U 45`, …). Po wszystkim urządzenie samo się
restartuje i przez kilka sekund pokazuje nowy numer wersji. Ustawienia zostają bez zmian: Wi-Fi, login
Spotify, głośność i wejście. Całość trwa około pół minuty.

Pamięć mieści dwie kopie programu. Nowa zapisuje się obok działającej, a urządzenie przełącza się na nią
dopiero wtedy, gdy przyszła w całości i jest sprawdzona, więc przerwane połączenie w połowie niczego nie
psuje. Nie ma za to automatycznego powrotu: jeśli nowa wersja nie wystartuje poprawnie, potrzebny jest
znowu kabel USB.

### Wgrywanie gotowego wydania

Jeśli nie chcesz kompilować sam, pobierz pliki ze strony
[Releases](https://github.com/pjwasowicz/audio-mini-esp32/releases). Każde wydanie ma dwa:

- `audioesp-X.Y-pelny.bin`: cały obraz pamięci, do pierwszego wgrania przez USB.
- `audioesp-X.Y-ota.bin`: sam program, do aktualizacji przez Wi-Fi urządzenia, które już ma Audio mini.

Obraz z wydania nie ma wpisanej sieci Wi-Fi. Po wgraniu ustawiasz ją z menu gałki (`CONF`, opis
wyżej w „Połączenie z Twoim Wi-Fi”). Potrzebny jest moduł ESP32 z PSRAM (WROVER); na płytce z WROOM
działa wszystko poza Spotify.

**Pierwszy raz, przez USB.** Najprościej w przeglądarce: otwórz
[narzędzie Espressif](https://espressif.github.io/esptool-js/) w Chrome albo Edge, kliknij „Connect”,
wybierz port płytki, dodaj `audioesp-X.Y-pelny.bin` pod adresem `0x0` i kliknij „Program”. Z wiersza
poleceń:

```bash
pip install esptool
esptool --chip esp32 --port /dev/cu.usbserial-XXXX --baud 460800 write_flash 0x0 audioesp-X.Y-pelny.bin
```

Na Windows port to np. `COM3`, na Linuksie `/dev/ttyUSB0`. Jeśli płytka nie odpowiada, przytrzymaj
przycisk BOOT w czasie łączenia. Pełny obraz kasuje zapisane ustawienia (Wi-Fi, logowanie Spotify,
głośność), więc używaj go tylko przy pierwszym wgraniu albo żeby zacząć od zera.

**Kolejne aktualizacje, przez Wi-Fi.** Wyślij plik `-ota.bin` na adres urządzenia z listy w routerze:

```bash
curl --data-binary @audioesp-X.Y-ota.bin -H "Content-Type: application/octet-stream" \
  http://192.168.1.130:8080/api/aktualizacja
```

Wyświetlacz odlicza wysyłanie (`U 12`, `U 45`, …), potem urządzenie restartuje się z nową wersją
i zachowuje wszystkie ustawienia. Obraz z wydania nie ma hasła do aktualizacji, więc każdy w Twojej
sieci domowej mógłby wgrać mu program. Jeśli to dla Ciebie ważne, skompiluj go sam z ustawionym
`CONFIG_AUDIO_OTA_HASLO`.

`SHA256SUMS.txt` zawiera sumy kontrolne plików, gdybyś chciał sprawdzić pobrane pliki
(`shasum -a 256 -c SHA256SUMS.txt`). Pliki wydania zrobisz sam poleceniem `make wydanie`; trafiają do
`wydanie/`.

## Pod spodem

Część od Spotify nie jest moja. To [cspot](https://github.com/feelfreelinux/cspot), otwarty klient
Spotify na tyle mały, że mieści się w ESP32. Przy pierwszym `make` skrypt `setup.sh` pobiera go
i nakłada moje poprawki z `patches/`.

Na te poprawki poszło najwięcej czasu. Na początku urządzenie grało kilka minut i samo się restartowało,
najczęściej wtedy, gdy wciskałem pauzę albo przełączałem na telewizor. Przyczyny okazały się takie:

- Przy pauzie muzyka cichnie przez pół sekundy. Kod tego wyciszania robił o jeden krok za dużo
  i zapisywał w pamięci, która należała do czegoś innego. To tłumaczy większość restartów.
- Bufor dźwięku miał odwrotnie sprawdzane, czy jest pełny. Gdy się zapełnił, kawałki muzyki były
  ucinane, a reszta się rozjeżdżała.
- Za każdym razem, gdy połączenie ze Spotify zrywało się i wracało, części programu, która się tym
  zajmuje, brakowało pamięci roboczej i padała.
- Gałka, pilot i strona WWW mogły odezwać się do Spotify w tej samej chwili, a biblioteka nie była na
  to przygotowana.
- Zaraz po starcie licznik uznawał, że Spotify od dawna milczy, i rozłączał.

Przy słabszym Wi-Fi dźwięk dalej się zacinał. Pomogły dwie zmiany: większy bufor, teraz na 9 sekund
muzyki, i wyłączenie przetwarzania dźwięku, które obrabiało każdą próbkę, choć do czegokolwiek jest
potrzebne tylko przy wyciszaniu na pauzę. Procesor tracił na nie sporo czasu i dekodowanie ledwo
nadążało.

### Logowanie do Spotify i stabilne połączenie

W grudniu 2026 urządzenie łączyło się, ale nic nie grało, potem traciło połączenie po kilku godzinach,
a na koniec iPhone zabierał muzykę z powrotem. Przyczyn było kilka. Większość naprawiłem, przenosząc
rozwiązania z [go-librespot](https://github.com/devgianlu/go-librespot), bo on nadąża za zmianami
Spotify, a cspot nie.

- **W ogóle nie grało.** Żeby pobrać utwór, urządzenie potrzebuje tokenu z serwera login5 Spotify.
  Identyfikator aplikacji w kodzie został zmieniony na inny i login5 odrzucał każde zapytanie. Wrócił
  ten sam identyfikator, którego używa librespot.
- **Zapisane logowanie przestawało działać.** Urządzenie zapisywało nową kopię danych przy każdym
  połączeniu, a przez pewien czas kasowało je, gdy coś poszło nie tak. Teraz, jak go-librespot, zapisuje
  dane tylko raz, gdy wybierzesz je w telefonie, i nigdy ich nie kasuje.
- **Muzyka stawała po około 9 godzinach.** cspot odnawiał token zawsze tymi samymi danymi i to co 30
  minut, bo ignorował, jak długo token jest ważny. Spotify w końcu te dane odrzucał. Teraz token odnawia
  się danymi, które login5 odsyła za każdym razem. Urządzenie wysyła też nagłówek „client token”
  i rozwiązuje małe zadanie obliczeniowe login5 (hashcash), wszystko jak w go-librespot. Od tej zmiany
  grało ponad 10 godzin bez przerwy. Po drodze wyszło, że biblioteka HTTP wysyłała dwa nagłówki
  `Accept`, a serwer Spotify brał pierwszy i nic nie odpowiadał.
- **Wybranie urządzenia w telefonie dawało ciszę.** Telefon tworzy dane logowania dla aplikacji, którą
  urządzenie podaje w odpowiedzi w sieci lokalnej. Bez tego pola telefon robił dane dla innej aplikacji,
  które serwery Spotify przyjmowały tylko w połowie: urządzenie się łączyło, ale login5 je odrzucał.
  Pole wróciło. Gdy zapisane logowanie przestanie działać, urządzenie startuje bez sesji, więc telefon
  musi wysłać nowe dane, zamiast tylko przenieść muzykę na urządzenie, które nie może grać.
- **Pierwszy utwór po wybraniu urządzenia był pomijany.** Odtwarzacz łapał stary utwór chwilę przed
  nadejściem nowej kolejki, uznawał go za nieudany i zgłaszał Spotify koniec utworu.
- **iPhone 16 zabierał muzykę po zablokowaniu ekranu.** iPhone 14 tego nie robił. cspot podaje Spotify,
  co urządzenie umie: 9 pozycji, ale licznik był wpisany na sztywno jako 8, więc ostatnia, czyli lista
  tego, co urządzenie potrafi odtworzyć, zawsze ginęła. Przy blokadzie nowsza aplikacja Spotify sprawdza
  urządzenie, uznaje, że nic nie zagra, i przejmuje muzykę. Ta sama poprawka jest w nowszym cspot
  ([PR #179](https://github.com/feelfreelinux/cspot/pull/179)).

Urządzenie może być zalogowane tylko na jedno konto Spotify naraz. Gdy ktoś inny wybierze je w swoim
telefonie, restartuje się z jego kontem. To normalne, a nie błąd.

Jeśli chcesz pogrzebać: strona WWW korzysta z małego API w JSON (`/api/status`, `/api/system`,
`/api/wejscie`, `/api/strojenie`, `/api/resety`, `/api/log`, `/api/token`). `/api/resety` pokazuje
dziesięć ostatnich restartów z przyczyną. Bez niego tych błędów bym nie znalazł. `/api/log` pokazuje
ostatnie 100 linii logu, a `/api/token` stan logowania do Spotify (`POST` na ten adres raz odnawia
token, do testów).

Dokładny opis każdego błędu, z kodem i poprawką, jest w [docs/cspot-bledy.md](docs/cspot-bledy.md).

Komentarze w kodzie są po polsku.

## Licencja

GPL-3.0 (plik `LICENSE`), tak samo jak cspot, na którym opiera się część od Spotify.
