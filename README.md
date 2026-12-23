# Azaan Automation (ESP32)

ESP32 firmware that plays the Azaan automatically at each prayer time. It fetches
daily prayer times from the [Aladhan API](https://aladhan.com/prayer-times-api),
keeps time with NTP (DS3231 RTC as backup), and shows the time, temperature/humidity
and upcoming prayers on a 16x2 LCD.

## Features

- Daily prayer times for a configurable location (default: Srinagar, method 3, Hanafi Asr)
- Plays each Azaan once per day on a DFPlayer Mini
- **Ramadan mode** (switch in the app): Suhoor alarm 50 min before Fajr; Iftar track at Maghrib, Maghrib Azaan 1 min later. Off by default; when off, only the five Azaans play.
- LCD bottom row rotates through the **next 5 prayers** every 3 s, continuing into tomorrow (→ today, ☾ moon icon = tomorrow)
- If a prayer minute is missed (busy network, restart), it still plays up to 2 minutes late
- Works offline from the RTC; retries WiFi, NTP and prayer-time fetches automatically
- Connects to the strongest of several saved WiFi networks
- **Azaan app** on your phone over home WiFi, Bluetooth or the setup hotspot: status, per-prayer on/off, volume, Ramadan mode, preferred WiFi networks, API key

## Hardware & wiring

| Part | ESP32 pins |
|---|---|
| 16x2 I2C LCD (addr `0x27`) | SDA 21, SCL 22 (I2C bus 0) |
| DS3231 RTC | SDA 22, SCL 21 (I2C bus 1, pins intentionally swapped) |
| DFPlayer Mini | ESP32 RX 16 ← DFPlayer TX, ESP32 TX 17 → DFPlayer RX, ADKEY1 → GPIO 25 |
| DHT11 | Data → GPIO 26 |
| Status LEDs | WiFi 14, DFPlayer 5, DHT 2, RTC 12, ESP32 13 |

## SD card tracks (DFPlayer)

The DFPlayer plays tracks by their order on the SD card, so name them `0001.mp3`…`0007.mp3` and copy them onto a freshly formatted card in that order.

| Track | Plays at |
|---|---|
| `0001.mp3` | Fajr |
| `0002.mp3` | Dhuhr |
| `0003.mp3` | Asr |
| `0004.mp3` | Iftar at Maghrib (Ramadan mode only) |
| `0005.mp3` | Maghrib Azaan (at Maghrib; 1 min after Iftar in Ramadan mode) |
| `0006.mp3` | Isha |
| `0007.mp3` | Suhoor alarm, 50 min before Fajr (Ramadan mode only) |

## Setup

1. Install [PlatformIO](https://platformio.org/) (VS Code extension or CLI).
2. Create your secrets file and fill in your WiFi networks, hotspot password and Aladhan API key:
   ```sh
   cp include/secrets.example.h include/secrets.h
   ```
   `include/secrets.h` is gitignored. It is compiled into the firmware when you
   build, so the device gets the credentials but they never go to GitHub.
3. Adjust location, timezone, calculation method and timings in `include/config.h` if needed.
4. Build and flash, then watch the serial log:
   ```sh
   pio run -t upload
   pio device monitor   # 115200 baud
   ```

## The Azaan app (control from your phone)

One app page controls everything: **live status**, **prayer times** with a per-prayer
**Azaan on/off** switch, **volume** and test playback, **Ramadan mode**, **WiFi networks**
(including which one to prefer) and the **Aladhan API key**. The same page connects in
three ways:

| How | Where it works | Open |
|---|---|---|
| **Home WiFi** | Phone on the same WiFi as the device | `http://azaan.local`, or the IP the LCD shows at startup. Login: `admin` + hotspot password |
| **Bluetooth** | Within ~10 m, no WiFi needed (Chrome on Android or a computer; not iPhone) | The GitHub Pages copy of the app (see below), then tap **Connect via Bluetooth**. The first time, Android asks for the PIN (`BLE_PASSKEY` in `secrets.h`) |
| **Setup hotspot** | Anywhere, no WiFi needed | Join WiFi **Azaan-Setup** (hotspot password). The app opens by itself, or go to `http://192.168.4.1` |

**When the hotspot opens:** automatically if no saved WiFi connects at startup (e.g. at a
new place or after a router password change), or on demand by pressing **reset 3 times**
during startup (LCD shows `Again for setup`, then `Opening setup...`). It closes after 10
minutes of no use. Prayers keep playing the whole time.

**Preferred WiFi:** the device connects to the first network in the app's list that it can
reach with a usable signal (above -80 dBm), not simply the strongest. Use the arrows to
reorder, or **Use** to switch now. On first boot the list is filled from `secrets.h`;
after that it's managed from the app.

### Publishing the Bluetooth app (GitHub Pages, one-time)
Browsers only allow Bluetooth on `https://` pages, so the app is also published from
`docs/index.html`:
1. On GitHub: repo **Settings → Pages → Build and deployment**: Source **Deploy from a
   branch**, Branch **main**, folder **/docs**, **Save**.
2. After a minute the app is at `https://<your-github-username>.github.io/AzaanAutomationProject/`.
3. Open it in Chrome on Android, then menu **⋮ → Add to Home screen** to use it like an app.

The device serves the same file over WiFi (embedded at build time by
`scripts/embed_web_ui.py`), so edit `docs/index.html` and re-flash to update both.

### API
The app talks to a small JSON API, the same over WiFi (`POST /api`) and Bluetooth. The
commands are listed in `include/Api.h`. Example:
```sh
curl -u admin:PASSWORD -H 'Content-Type: application/json' \
     -d '{"cmd":"status"}' http://azaan.local/api
```

## How it works

- **Boot:** LCD → RTC → LEDs → DHT11 → WiFi → NTP sync (sets RTC) → DFPlayer → fetch today's and tomorrow's times.
- **Loop:** LCD refresh every second, Azaan check every 10 s.
- **Prayer times** refresh daily after 02:00. A failed fetch, including at boot, is retried every 5 minutes.
- **Time:** NTP when synced (retried every 10 min until it works, then daily), otherwise RTC. If neither clock is available, nothing plays.

## Tests

The scheduling logic (which prayer is next, when to play, catch-up, Ramadan) and the WiFi
network choice live in `include/PrayerLogic.h` and `include/WifiLogic.h`, with unit tests
that run on your computer:
```sh
pio test -e native
```

## Project layout

| File | Purpose |
|---|---|
| `src/main.cpp` | Boot sequence and main loop |
| `src/AzaanTimes.cpp` | Aladhan fetch, daily refresh, Azaan scheduling |
| `src/TimeManager.cpp` | NTP sync, RTC fallback, date/time helpers |
| `src/RCTManager.cpp` | DS3231 RTC on second I2C bus |
| `src/DFPlayerManager.cpp` | Audio playback |
| `src/LCDManager.cpp` | 16x2 display layout and rotation |
| `src/WiFiManager.cpp` | WiFi by preference order, non-blocking reconnect |
| `src/Api.cpp` | JSON API used by the app (commands in `include/Api.h`) |
| `src/BleManager.cpp` | Bluetooth (NimBLE) transport for the API, PIN pairing |
| `src/ConfigPortal.cpp` | Web server (app + `/api`), azaan.local, "Azaan-Setup" hotspot, triple-reset detection |
| `docs/index.html` | The app (served by the device and by GitHub Pages) |
| `src/CredentialStore.cpp` | Settings saved in flash (NVS): WiFi list, API key, Ramadan, prayer switches, volume |
| `src/DHT11Sensor.cpp` | Temperature/humidity |
| `src/LEDManager.cpp` | Status LEDs |
| `include/PrayerLogic.h`, `include/WifiLogic.h` | Pure scheduling / network-choice logic (unit-tested) |
| `include/config.h` | All tunable settings |
| `include/secrets.h` | Your credentials (local only) |
