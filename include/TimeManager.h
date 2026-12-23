#ifndef TIMEMANAGER_H
#define TIMEMANAGER_H

#include <Arduino.h>
#include <time.h>

extern bool timeSynced; // true once NTP has synchronised the system clock

void syncTimeWithMultipleServers();
void handleTimeSync(); // call from loop(): retries / periodic resync

// Fills `out` with local time from NTP-synced clock, else RTC. False if neither is available.
bool getLocalDateTime(struct tm &out);

String getCurrentTime();               // "HH:MM:SS" ("00:00:00" if no clock available)
String getCurrentDate();               // "YYYY-MM-DD" ("" if no clock available)
String getDateForApi(int dayOffset);   // "DD-MM-YYYY" for today + dayOffset ("" if unavailable)

#endif
