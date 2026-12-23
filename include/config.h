// config.h - all user-tunable settings in one place (no secrets here).
#ifndef CONFIG_H
#define CONFIG_H

#define FIRMWARE_VERSION "3.0.0"

// ---------- Prayer time calculation (Aladhan API) ----------
#define PRAYER_LOCATION "Srinagar%2C%20India" // URL-encoded address
#define PRAYER_TIMEZONE "Asia/Kolkata"
#define PRAYER_METHOD 3 // Muslim World League
#define PRAYER_SCHOOL 1 // 1 = Hanafi Asr
// Per-prayer minute adjustments: Imsak,Fajr,Sunrise,Dhuhr,Asr,Maghrib,Sunset,Isha,Midnight
#define PRAYER_TUNE "4%2C0%2C0%2C0%2C0%2C0%2C0%2C4%2C-6"

// ---------- Clock ----------
#define GMT_OFFSET_SEC 19800 // GMT+5:30 (IST)
#define DAYLIGHT_OFFSET_SEC 0

// ---------- Schedule ----------
#define DAILY_REFRESH_TIME "02:00"                     // fetch new prayer times after this time each day
#define FETCH_RETRY_INTERVAL_MS (5UL * 60UL * 1000UL)  // retry failed fetch every 5 min
#define NTP_RETRY_INTERVAL_MS (10UL * 60UL * 1000UL)   // retry NTP every 10 min until synced
#define NTP_RESYNC_INTERVAL_MS (24UL * 60UL * 60UL * 1000UL) // resync NTP daily once synced
#define WIFI_RETRY_INTERVAL_MS (60UL * 1000UL)         // rescan WiFi networks every 60s while offline
#define WIFI_CONNECT_TIMEOUT_MS 10000                  // give each network this long to connect
#define WIFI_MIN_GOOD_RSSI (-80)                       // weaker preferred networks are tried only after stronger ones

// ---------- Bluetooth ----------
#define BLE_DEVICE_NAME "Azaan" // name shown when the app scans; PIN is BLE_PASSKEY in secrets.h
#define BLE_NOTIFY_CHUNK_MAX 240 // reply packet size; fits one stack buffer each

// ---------- WiFi setup hotspot ----------
#define PORTAL_AP_NAME "Azaan-Setup"                    // hotspot name (password is in secrets.h)
#define CONFIG_PORTAL_TIMEOUT_MS (10UL * 60UL * 1000UL) // close after 10 min without activity
#define CONFIG_BUTTON_PIN 0                             // BOOT button on most ESP32 dev boards
#define CONFIG_BUTTON_HOLD_MS 3000                      // hold this long to open the hotspot
#define QUICK_RESTARTS_FOR_HOTSPOT 3                    // press reset this many times in a row (during startup) to open the hotspot
#define QUICK_RESTART_WINDOW_MS 10000                   // a boot counts as "quick" if reset again before running this long

// ---------- Settings page on the home WiFi ----------
#define MDNS_HOSTNAME "azaan"   // http://azaan.local
#define SETTINGS_USERNAME "admin" // login for azaan.local; password = PORTAL_AP_PASSWORD (secrets.h)

// ---------- Network timeouts ----------
#define HTTP_TIMEOUT_MS 5000          // connect / read timeout for the prayer-time API
#define HTTP_HANDSHAKE_TIMEOUT_SEC 10 // TLS handshake timeout (library default is 120 s)

// ---------- Azaan ----------
#define AZAAN_CATCHUP_MINUTES 2 // if a prayer minute was missed (busy/restart), still play up to 2 min late

// ---------- LCD ----------
#define LCD_PRAYER_ROTATE_MS 3000 // bottom row: show each upcoming prayer for 3 s

// ---------- Ramadan ----------
#define RAMADAN_MODE_DEFAULT false // Suhoor alarm + Iftar track; toggle from the Azaan-Setup hotspot page
#define SUHOOR_MINUTES_BEFORE_FAJR 50
#define MAGHRIB_AZAAN_MINUTES_AFTER_IFTAR 1

// ---------- Audio (DFPlayer track numbers on the SD card) ----------
#define DFPLAYER_VOLUME 30 // default 0-30; change from the settings page
#define TRACK_FAJR 1
#define TRACK_DHUHR 2
#define TRACK_ASR 3
#define TRACK_IFTAR 4
#define TRACK_MAGHRIB 5
#define TRACK_ISHA 6
#define TRACK_SUHOOR 7

#endif // CONFIG_H
