# Azaan Automation (ESP32)

ESP32 firmware that plays the Azaan automatically at each prayer time. It fetches
daily prayer times from the [Aladhan API](https://aladhan.com/prayer-times-api),
keeps time with NTP (DS3231 RTC as backup), and shows the time, temperature/humidity
and upcoming prayers on a 16x2 LCD.

## Features

- Daily prayer times for a configurable location (default: Srinagar, method 3, Hanafi Asr)
- Plays each Azaan once per day on a DFPlayer Mini
- **Ramadan mode** (switch on the setup hotspot page): Suhoor alarm 50 min before Fajr; Iftar track at Maghrib, Maghrib Azaan 1 min later. Off by default; when off, only the five Azaans play.
- LCD bottom row rotates through the **next 5 prayers** every 3 s, continuing into tomorrow (→ today, ☾ moon icon = tomorrow)
- If a prayer minute is missed (busy network, restart), it still plays up to 2 minutes late
- Works offline from the RTC; retries WiFi, NTP and prayer-time fetches automatically
- Connects to the strongest of several saved WiFi networks
- **"Azaan-Setup" hotspot** to change WiFi networks or the API key from your phone, with no re-flashing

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

## Changing WiFi from your phone (setup hotspot)

The hotspot opens **automatically** if the device can't join any WiFi at boot. You can
also open it **any time**: once the device is running, hold the **BOOT** button on the
ESP32 for 3 seconds. Don't hold it while plugging in, because that puts the board into flashing mode.

1. The LCD bottom row shows `AP:Azaan-Setup`.
2. On your phone, join WiFi **Azaan-Setup**. The password is `PORTAL_AP_PASSWORD` in `secrets.h`.
3. The setup page should open by itself. If it doesn't, open `http://192.168.4.1` in a browser.
4. Tap your network, type its password and tap **Save network**. You can save up to 5.
5. Tap **Finish & restart**. The device reboots and connects.

Prayers keep playing while the hotspot is open. It closes itself after 10 minutes of no use.
Networks saved this way stay on the device across reboots and re-flashing, and are used
alongside the built-in ones from `secrets.h`. The page can also remove saved networks,
turn **Ramadan mode** on or off, and change the Aladhan API key.

## How it works

- **Boot:** LCD → RTC → LEDs → DHT11 → WiFi → NTP sync (sets RTC) → DFPlayer → fetch today's and tomorrow's times.
- **Loop:** LCD refresh every second, Azaan check every 10 s.
- **Prayer times** refresh daily after 02:00. A failed fetch, including at boot, is retried every 5 minutes.
- **Time:** NTP when synced (retried every 10 min until it works, then daily), otherwise RTC. If neither clock is available, nothing plays.

## Tests

The scheduling logic (which prayer is next, when to play, catch-up, Ramadan) lives in
`include/PrayerLogic.h` and has unit tests that run on your computer:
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
| `src/WiFiManager.cpp` | Multi-network WiFi with non-blocking reconnect |
| `src/ConfigPortal.cpp` | "Azaan-Setup" hotspot and setup page |
| `src/CredentialStore.cpp` | WiFi networks / API key saved in flash (NVS) |
| `src/DHT11Sensor.cpp` | Temperature/humidity |
| `src/LEDManager.cpp` | Status LEDs |
| `include/PrayerLogic.h` | Pure scheduling logic (unit-tested) |
| `include/config.h` | All tunable settings |
| `include/secrets.h` | Your credentials (local only) |
