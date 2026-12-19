#include "AzaanTimes.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "DFPlayerManager.h"
#include "TimeManager.h"
#include "config.h"
#include "CredentialStore.h"

// Defaults used until the first successful fetch.
String fajrTime = "05:48";
String otherPrayerTimes[4] = {"12:45", "16:30", "18:00", "20:31"};
String nextDayFajrTime = "";
bool nextDayFajrValid = false;

// Fetch state
static String todayFetchedFor = "";    // YYYY-MM-DD for which today's times were fetched
static String tomorrowFetchedFor = ""; // YYYY-MM-DD (of *today*) for which tomorrow's Fajr was fetched
static unsigned long lastFetchAttempt = 0;

// Helper: add minutes to "HH:MM", wrapping around midnight
static String addMinutesToTime(const String &timeStr, int minutesToAdd)
{
  int total = timeStr.substring(0, 2).toInt() * 60 + timeStr.substring(3, 5).toInt() + minutesToAdd;
  total = ((total % 1440) + 1440) % 1440;
  char buf[6];
  snprintf(buf, sizeof(buf), "%02d:%02d", total / 60, total % 60);
  return String(buf);
}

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

// Aladhan sometimes appends a zone, e.g. "05:48 (IST)" - keep just "HH:MM".
static bool extractTime(JsonVariantConst v, String &out)
{
  const char *s = v.as<const char *>();
  if (s == nullptr || strlen(s) < 5 || s[2] != ':')
  {
    return false;
  }
  out = String(s).substring(0, 5);
  return true;
}

// GET timings for one date. Fills times[0..4] = Fajr, Dhuhr, Asr, Maghrib, Isha.
static bool fetchTimings(const String &dateDDMMYYYY, String times[5])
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
  HTTPClient http;
  http.setTimeout(5000);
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
  const char *keys[5] = {"Fajr", "Dhuhr", "Asr", "Maghrib", "Isha"};
  String parsed[5];
  for (int i = 0; i < 5; i++)
  {
    if (!extractTime(t[keys[i]], parsed[i]))
    {
      Serial.printf("✗ Missing/invalid %s time in response\n", keys[i]);
      return false;
    }
  }
  for (int i = 0; i < 5; i++)
  {
    times[i] = parsed[i];
  }
  return true;
}

void printPrayerTimes()
{
  Serial.println("Prayer times:");
  Serial.println("  Fajr:    " + fajrTime);
  Serial.println("  Dhuhr:   " + otherPrayerTimes[0]);
  Serial.println("  Asr:     " + otherPrayerTimes[1]);
  Serial.println("  Maghrib: " + otherPrayerTimes[2]);
  Serial.println("  Isha:    " + otherPrayerTimes[3]);
  Serial.println("  Tomorrow Fajr: " + (nextDayFajrValid ? nextDayFajrTime : String("(not fetched)")));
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

  // New day: tomorrow's Fajr from yesterday is no longer "tomorrow".
  if (tomorrowFetchedFor != today)
  {
    nextDayFajrValid = false;
  }

  if (todayFetchedFor != today)
  {
    String times[5];
    if (fetchTimings(getDateForApi(0), times))
    {
      fajrTime = times[0];
      for (int i = 0; i < 4; i++)
      {
        otherPrayerTimes[i] = times[i + 1];
      }
      todayFetchedFor = today;
      Serial.println("✓ Today's prayer times updated");
    }
  }

  if (tomorrowFetchedFor != today)
  {
    String times[5];
    if (fetchTimings(getDateForApi(1), times))
    {
      nextDayFajrTime = times[0];
      nextDayFajrValid = true;
      tomorrowFetchedFor = today;
      Serial.println("✓ Tomorrow's Fajr: " + nextDayFajrTime);
    }
  }

  printPrayerTimes();
  return todayFetchedFor == today;
}

void handlePrayerTimesRefresh()
{
  String today = getCurrentDate();
  if (today == "")
  {
    return;
  }

  // Day rolled over: yesterday's "tomorrow Fajr" is today's Fajr. Use it until the
  // daily refresh so the Suhoor alarm and Fajr Azaan use the correct day's time.
  if (nextDayFajrValid && tomorrowFetchedFor != today)
  {
    fajrTime = nextDayFajrTime;
    nextDayFajrValid = false;
    Serial.println("New day: using fetched Fajr " + fajrTime + " until daily refresh");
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

// ---------- Azaan triggering ----------

struct AzaanEvent
{
  const char *name;
  int track;
};

static const AzaanEvent EVENTS[] = {
    {"SUHOOR ALARM", TRACK_SUHOOR},
    {"FAJR AZAAN", TRACK_FAJR},
    {"DHUHR AZAAN", TRACK_DHUHR},
    {"ASR AZAAN", TRACK_ASR},
    {"MAGHRIB - IFTAR", TRACK_IFTAR},
    {"MAGHRIB AZAAN", TRACK_MAGHRIB},
    {"ISHA AZAAN", TRACK_ISHA},
};
static const int NUM_EVENTS = sizeof(EVENTS) / sizeof(EVENTS[0]);
static String lastPlayedDate[NUM_EVENTS]; // date each event last played, so it plays once per day

void checkAndTriggerAzaan()
{
  struct tm t;
  if (!getLocalDateTime(t))
  {
    return; // no reliable clock - never play at a wrong time
  }

  char nowBuf[6];
  snprintf(nowBuf, sizeof(nowBuf), "%02d:%02d", t.tm_hour, t.tm_min);
  String now(nowBuf);
  String today = getCurrentDate();

  String eventTimes[NUM_EVENTS] = {
      addMinutesToTime(fajrTime, -SUHOOR_MINUTES_BEFORE_FAJR),
      fajrTime,
      otherPrayerTimes[0],
      otherPrayerTimes[1],
      otherPrayerTimes[2],
      addMinutesToTime(otherPrayerTimes[2], MAGHRIB_AZAAN_MINUTES_AFTER_IFTAR),
      otherPrayerTimes[3],
  };

  for (int i = 0; i < NUM_EVENTS; i++)
  {
    if (now == eventTimes[i] && lastPlayedDate[i] != today)
    {
      lastPlayedDate[i] = today;
      Serial.printf("=== TIME FOR %s ===\n", EVENTS[i].name);
      playAzaan(EVENTS[i].track);
      return; // one event per check
    }
  }
}
