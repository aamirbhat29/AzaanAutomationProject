#ifndef AZAAN_TIMES_H
#define AZAAN_TIMES_H

#include <Arduino.h>

// Today's prayer times as "HH:MM" (24h). Defaults are used until the first successful fetch.
extern String fajrTime;
extern String otherPrayerTimes[4]; // Dhuhr, Asr, Maghrib, Isha
extern String nextDayFajrTime;     // tomorrow's Fajr, valid only if nextDayFajrValid
extern bool nextDayFajrValid;

bool fetchPrayerTimes();           // fetch today's + tomorrow's times now; true if today's succeeded
void handlePrayerTimesRefresh();   // call from loop(): daily refresh + retry after failures
void checkAndTriggerAzaan();       // call from loop(): plays each event once per day at its minute
void printPrayerTimes();

#endif
