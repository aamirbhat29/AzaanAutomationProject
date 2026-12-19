#ifndef AZAAN_TIMES_H
#define AZAAN_TIMES_H

#include <Arduino.h>
#include "PrayerLogic.h"

// Prayer times as "HH:MM" (24h), index 0=Fajr 1=Dhuhr 2=Asr 3=Maghrib 4=Isha.
// Defaults are used until the first successful fetch.
extern const char *const PRAYER_NAMES[NUM_PRAYERS];
extern String todayTimes[NUM_PRAYERS];
extern String tomorrowTimes[NUM_PRAYERS]; // valid only if tomorrowValid
extern bool tomorrowValid;

struct UpcomingPrayer
{
  const char *name;
  String time; // "HH:MM"
  bool tomorrow;
};

bool fetchPrayerTimes();         // fetch today's + tomorrow's times now; true if today's succeeded
void handlePrayerTimesRefresh(); // call from loop(): daily refresh + retry after failures
void checkAndTriggerAzaan();     // call from loop(): plays each event once per day (with catch-up)
void printPrayerTimes();

// Next 5 prayers in order, continuing into tomorrow (for the LCD rotation).
void getUpcomingPrayers(UpcomingPrayer out[NUM_PRAYERS]);

// Settings saved on the device. Call loadAzaanSettings() once in setup().
void loadAzaanSettings();
bool isRamadanMode(); // Suhoor alarm + Iftar track
void setRamadanMode(bool on);
bool isPrayerEnabled(int index); // per-prayer Azaan on/off (0=Fajr..4=Isha)
void setPrayerEnabled(int index, bool on);

String getLastFetchStatus(); // e.g. "2026-12-20 02:00 ok", or "never"

#endif
