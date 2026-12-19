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

// Ramadan mode: Suhoor alarm + Iftar track. Saved on the device.
void loadRamadanMode(); // call once in setup()
bool isRamadanMode();
void setRamadanMode(bool on);

#endif
