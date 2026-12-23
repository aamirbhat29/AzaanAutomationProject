#include "AzaanTimes.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "DFPlayerManager.h"
#include "TimeManager.h"
#include "PrayerLogic.h"
#include "CredentialStore.h"
#include "config.h"

const char *const PRAYER_NAMES[NUM_PRAYERS] = {"Fajr", "Dhuhr", "Asar", "Magrib", "Isha"};

// Defaults used until the first successful fetch.
String todayTimes[NUM_PRAYERS] = {"05:48", "12:45", "16:30", "18:00", "20:31"};
String tomorrowTimes[NUM_PRAYERS] = {"", "", "", "", ""};
bool tomorrowValid = false;

// Fetch state
static String todayFetchedFor = "";    // YYYY-MM-DD for which today's times were fetched
static String tomorrowFetchedFor = ""; // YYYY-MM-DD (of *today*) for which tomorrow's times were fetched
static unsigned long lastFetchAttempt = 0;

static bool ramadanMode = false;  // cached copy of the saved setting
static uint8_t prayerMask = 0x1F; // bit i = prayer i enabled (cached)
static String lastFetchStatus = "never";

// ---------- Fetching ----------

static String buildAladhanUrl(const String &dateDDMMYYYY)
{
  return String("https://api.aladhan.com/v1/timingsByAddress/") + dateDDMMYYYY +
         "?address=" + PRAYER_LOCATION +
         "&x7xapikey=" + getAladhanApiKey() +
         "&method=" + String(PRAYER_METHOD) +
         "&shafaq=general&tune=" + PRAYER_TUNE +
         "&school=" + String(PRAYER_SCHOOL) +
         "&midnightMode=0" +
         "&timezonestring=" + PRAYER_TIMEZONE +
         "&calendarMethod=UAQ";
}

// Aladhan sometimes appends a zone, e.g. "05:48 (IST)" - keep just a valid "HH:MM".
static bool extractTime(JsonVariantConst v, String &out)
{
  const char *s = v.as<const char *>();
  if (timeToMinutes(s) < 0)
  {
    return false;
  }
  out = String(s).substring(0, 5);
  return true;
}

// GET timings for one date. Fills times[0..4] = Fajr, Dhuhr, Asr, Maghrib, Isha.
static bool fetchTimings(const String &dateDDMMYYYY, String times[NUM_PRAYERS])
{
  if (WiFi.status() != WL_CONNECTED)
  {
    Serial.println("WiFi not connected, cannot fetch prayer times.");
    return false;
  }

  String url = buildAladhanUrl(dateDDMMYYYY);
  Serial.println("Fetching prayer times for " + dateDDMMYYYY);

  // Certificate is not verified (no root CA stored); acceptable for public prayer-time data.
  WiFiClientSecure client;
  client.setInsecure();
  client.setHandshakeTimeout(HTTP_HANDSHAKE_TIMEOUT_SEC); // default is 120 s, which could block past a prayer minute
  HTTPClient http;
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  http.begin(client, url);
  int code = http.GET();
  if (code != 200)
  {
    Serial.printf("✗ HTTP request failed. Code: %d\n", code);
    http.end();
    return false;
  }

  // Only keep data.timings - the full response is several KB.
  JsonDocument filter;
  filter["data"]["timings"] = true;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getString(), DeserializationOption::Filter(filter));
  http.end();

  if (err)
  {
    Serial.print("✗ Failed to parse JSON: ");
    Serial.println(err.f_str());
    return false;
  }

  JsonObjectConst t = doc["data"]["timings"];
  const char *keys[NUM_PRAYERS] = {"Fajr", "Dhuhr", "Asr", "Maghrib", "Isha"};
  String parsed[NUM_PRAYERS];
  for (int i = 0; i < NUM_PRAYERS; i++)
  {
    if (!extractTime(t[keys[i]], parsed[i]))
    {
      Serial.printf("✗ Missing/invalid %s time in response\n", keys[i]);
      return false;
    }
  }
  for (int i = 0; i < NUM_PRAYERS; i++)
  {
    times[i] = parsed[i];
  }
  return true;
}

void printPrayerTimes()
{
  Serial.println("Prayer times (today / tomorrow):");
  for (int i = 0; i < NUM_PRAYERS; i++)
  {
    Serial.printf("  %-7s %s / %s\n", PRAYER_NAMES[i], todayTimes[i].c_str(),
                  tomorrowValid ? tomorrowTimes[i].c_str() : "(not fetched)");
  }
  Serial.printf("  Ramadan mode: %s\n", ramadanMode ? "ON (Suhoor + Iftar)" : "OFF");
  if (prayerMask != 0x1F)
  {
    Serial.print("  Muted:");
    for (int i = 0; i < NUM_PRAYERS; i++)
      if (!isPrayerEnabled(i))
        Serial.printf(" %s", PRAYER_NAMES[i]);
    Serial.println();
  }
}

bool fetchPrayerTimes()
{
  lastFetchAttempt = millis();

  String today = getCurrentDate();
  if (today == "")
  {
    Serial.println("✗ No date available (NTP and RTC both unavailable). Skipping fetch.");
    return false;
  }

  if (todayFetchedFor != today)
  {
    String times[NUM_PRAYERS];
    if (fetchTimings(getDateForApi(0), times))
    {
      for (int i = 0; i < NUM_PRAYERS; i++)
        todayTimes[i] = times[i];
      todayFetchedFor = today;
      Serial.println("✓ Today's prayer times updated");
    }
  }

  if (tomorrowFetchedFor != today)
  {
    String times[NUM_PRAYERS];
    if (fetchTimings(getDateForApi(1), times))
    {
      for (int i = 0; i < NUM_PRAYERS; i++)
        tomorrowTimes[i] = times[i];
      tomorrowValid = true;
      tomorrowFetchedFor = today;
      Serial.println("✓ Tomorrow's prayer times updated");
    }
  }

  printPrayerTimes();
  bool ok = (todayFetchedFor == today);
  lastFetchStatus = getCurrentDate() + " " + getCurrentTime().substring(0, 5) +
                    (ok && tomorrowFetchedFor == today ? " ok" : (ok ? " partial" : " failed"));
  return ok;
}

void handlePrayerTimesRefresh()
{
  String today = getCurrentDate();
  if (today == "")
  {
    return;
  }

  // Day rolled over: yesterday's "tomorrow" is today. Use those times until the
  // daily refresh so alarms, Azaans and the LCD use the correct day's times.
  if (tomorrowValid && tomorrowFetchedFor != "" && tomorrowFetchedFor != today)
  {
    for (int i = 0; i < NUM_PRAYERS; i++)
      todayTimes[i] = tomorrowTimes[i];
    tomorrowValid = false;
    Serial.println("New day: switched to the times fetched yesterday for today");
  }

  bool upToDate = (todayFetchedFor == today) && (tomorrowFetchedFor == today);
  if (upToDate)
  {
    return;
  }

  // After midnight, wait until DAILY_REFRESH_TIME before refreshing - unless we have
  // never fetched successfully (e.g. boot fetch failed), in which case retry now.
  bool neverFetched = (todayFetchedFor == "");
  String nowHHMM = getCurrentTime().substring(0, 5);
  if (!neverFetched && nowHHMM < DAILY_REFRESH_TIME)
  {
    return;
  }

  if (millis() - lastFetchAttempt < FETCH_RETRY_INTERVAL_MS)
  {
    return;
  }

  Serial.println("=== Refreshing prayer times ===");
  fetchPrayerTimes();
}

// ---------- LCD rotation ----------

void getUpcomingPrayers(UpcomingPrayer out[NUM_PRAYERS])
{
  struct tm t;
  int nowMin = getLocalDateTime(t) ? t.tm_hour * 60 + t.tm_min : 0;

  int todayMin[NUM_PRAYERS];
  for (int i = 0; i < NUM_PRAYERS; i++)
    todayMin[i] = timeToMinutes(todayTimes[i].c_str());

  int idx[NUM_PRAYERS];
  bool isTomorrow[NUM_PRAYERS];
  buildUpcoming(todayMin, nowMin, idx, isTomorrow);

  for (int k = 0; k < NUM_PRAYERS; k++)
  {
    int i = idx[k];
    out[k].name = PRAYER_NAMES[i];
    out[k].tomorrow = isTomorrow[k];
    // If tomorrow's times aren't known, today's are a close approximation (±1-2 min).
    out[k].time = (isTomorrow[k] && tomorrowValid) ? tomorrowTimes[i] : todayTimes[i];
  }
}

// ---------- Ramadan mode ----------

void loadAzaanSettings()
{
  ramadanMode = getSavedRamadanMode();
  prayerMask = getSavedPrayerMask();
}

bool isPrayerEnabled(int index)
{
  return index >= 0 && index < NUM_PRAYERS && (prayerMask & (1 << index));
}

void setPrayerEnabled(int index, bool on)
{
  if (index < 0 || index >= NUM_PRAYERS)
    return;
  if (on)
    prayerMask |= (1 << index);
  else
    prayerMask &= ~(1 << index);
  savePrayerMask(prayerMask);
  Serial.printf("%s Azaan %s\n", PRAYER_NAMES[index], on ? "ON" : "OFF");
}

String getLastFetchStatus()
{
  return lastFetchStatus;
}

bool isRamadanMode()
{
  return ramadanMode;
}

void setRamadanMode(bool on)
{
  ramadanMode = on;
  saveRamadanMode(on);
  Serial.printf("Ramadan mode %s\n", on ? "ON" : "OFF");
}

// ---------- Azaan triggering ----------

enum EventId
{
  EV_SUHOOR,
  EV_FAJR,
  EV_DHUHR,
  EV_ASR,
  EV_IFTAR,
  EV_MAGHRIB,
  EV_ISHA,
  NUM_EVENTS
};

static const char *const EVENT_NAMES[NUM_EVENTS] = {
    "SUHOOR ALARM", "FAJR AZAAN", "DHUHR AZAAN", "ASR AZAAN", "MAGHRIB - IFTAR", "MAGHRIB AZAAN", "ISHA AZAAN"};
static const int EVENT_TRACKS[NUM_EVENTS] = {
    TRACK_SUHOOR, TRACK_FAJR, TRACK_DHUHR, TRACK_ASR, TRACK_IFTAR, TRACK_MAGHRIB, TRACK_ISHA};

static String lastPlayedDate[NUM_EVENTS]; // date each event last played, so it plays once per day

void checkAndTriggerAzaan()
{
  struct tm t;
  if (!getLocalDateTime(t))
  {
    return; // no reliable clock - never play at a wrong time
  }
  int nowMin = t.tm_hour * 60 + t.tm_min;
  String today = getCurrentDate();

  int fajr = timeToMinutes(todayTimes[0].c_str());
  int maghrib = timeToMinutes(todayTimes[3].c_str());

  int eventMin[NUM_EVENTS];
  eventMin[EV_SUHOOR] = fajr < 0 ? -1 : addMinutesWrap(fajr, -SUHOOR_MINUTES_BEFORE_FAJR);
  eventMin[EV_FAJR] = fajr;
  eventMin[EV_DHUHR] = timeToMinutes(todayTimes[1].c_str());
  eventMin[EV_ASR] = timeToMinutes(todayTimes[2].c_str());
  eventMin[EV_IFTAR] = maghrib;
  // Ramadan: Iftar track at Maghrib, Azaan a minute later. Otherwise Azaan right at Maghrib.
  eventMin[EV_MAGHRIB] = (maghrib < 0) ? -1 : (ramadanMode ? addMinutesWrap(maghrib, MAGHRIB_AZAAN_MINUTES_AFTER_IFTAR) : maghrib);
  eventMin[EV_ISHA] = timeToMinutes(todayTimes[4].c_str());

  bool enabled[NUM_EVENTS];
  bool played[NUM_EVENTS];
  for (int i = 0; i < NUM_EVENTS; i++)
  {
    enabled[i] = true;
    played[i] = (lastPlayedDate[i] == today);
  }
  enabled[EV_SUHOOR] = ramadanMode;
  enabled[EV_IFTAR] = ramadanMode;
  enabled[EV_FAJR] = isPrayerEnabled(0);
  enabled[EV_DHUHR] = isPrayerEnabled(1);
  enabled[EV_ASR] = isPrayerEnabled(2);
  enabled[EV_MAGHRIB] = isPrayerEnabled(3);
  enabled[EV_ISHA] = isPrayerEnabled(4);

  bool markPlayed[NUM_EVENTS];
  int ev = selectEventToPlay(eventMin, enabled, played, NUM_EVENTS, nowMin, AZAAN_CATCHUP_MINUTES, markPlayed);
  if (ev < 0)
  {
    return;
  }

  for (int i = 0; i < NUM_EVENTS; i++)
  {
    if (markPlayed[i])
    {
      lastPlayedDate[i] = today;
      if (i != ev)
        Serial.printf("Skipping %s (superseded by %s)\n", EVENT_NAMES[i], EVENT_NAMES[ev]);
    }
  }

  int late = nowMin - eventMin[ev];
  Serial.printf("=== TIME FOR %s ===%s\n", EVENT_NAMES[ev], late > 0 ? " (catching up)" : "");
  playAzaan(EVENT_TRACKS[ev]);
}
