#include "TimeManager.h"
#include <WiFi.h>
#include "RCTManager.h"
#include "config.h"

bool timeSynced = false;
static unsigned long lastSyncAttempt = 0;

static const char *ntpServers[] = {"time.nist.gov", "pool.ntp.org", "time.google.com"};
static const int numNTPServers = sizeof(ntpServers) / sizeof(ntpServers[0]);

static void logRTCFallback()
{
  DateTime now = getCurrentRTC();
  Serial.printf("Using RTC time as fallback: %02d:%02d:%02d\n", now.hour(), now.minute(), now.second());
}

void syncTimeWithMultipleServers()
{
  lastSyncAttempt = millis();

  if (WiFi.status() != WL_CONNECTED)
  {
    Serial.println("WiFi not connected. Falling back to RTC time.");
    logRTCFallback();
    return;
  }

  for (int i = 0; i < numNTPServers; i++)
  {
    Serial.print("Trying to sync time with NTP server: ");
    Serial.println(ntpServers[i]);

    configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, ntpServers[i]);
    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 5000)) // wait up to 5s
    {
      Serial.printf("Time synchronized: %02d:%02d:%02d\n", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);

      if (isRTCAvailable())
      {
        rtc.adjust(DateTime(timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                            timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec));
      }
      timeSynced = true;
      return;
    }
  }

  Serial.println("Unable to sync time with any NTP server. Falling back to RTC time.");
  logRTCFallback();
}

void handleTimeSync()
{
  // Retry often until the first sync succeeds, then resync once a day.
  unsigned long interval = timeSynced ? NTP_RESYNC_INTERVAL_MS : NTP_RETRY_INTERVAL_MS;
  if (millis() - lastSyncAttempt >= interval && WiFi.status() == WL_CONNECTED)
  {
    Serial.println("Attempting to sync time with NTP servers...");
    syncTimeWithMultipleServers();
  }
}

bool getLocalDateTime(struct tm &out)
{
  if (timeSynced && getLocalTime(&out, 100))
  {
    return true;
  }

  if (isRTCAvailable())
  {
    DateTime now = rtc.now();
    memset(&out, 0, sizeof(out));
    out.tm_year = now.year() - 1900;
    out.tm_mon = now.month() - 1;
    out.tm_mday = now.day();
    out.tm_hour = now.hour();
    out.tm_min = now.minute();
    out.tm_sec = now.second();
    return true;
  }

  return false;
}

String getCurrentTime()
{
  struct tm t;
  if (!getLocalDateTime(t))
  {
    return "00:00:00";
  }
  char buf[40]; // sized for worst-case int formatting (silences -Wformat-truncation)
  snprintf(buf, sizeof(buf), "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
  return String(buf);
}

String getCurrentDate()
{
  struct tm t;
  if (!getLocalDateTime(t))
  {
    return "";
  }
  char buf[40]; // sized for worst-case int formatting (silences -Wformat-truncation)
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
  return String(buf);
}

String getDateForApi(int dayOffset)
{
  struct tm t;
  if (!getLocalDateTime(t))
  {
    return "";
  }
  // Noon avoids any edge effects when adding whole days.
  DateTime d = DateTime(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, 12, 0, 0) + TimeSpan(dayOffset, 0, 0, 0);
  char buf[40]; // sized for worst-case int formatting (silences -Wformat-truncation)
  snprintf(buf, sizeof(buf), "%02d-%02d-%04d", d.day(), d.month(), d.year());
  return String(buf);
}
