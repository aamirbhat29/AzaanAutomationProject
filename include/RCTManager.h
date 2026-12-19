#ifndef RCT_MANAGER_H
#define RCT_MANAGER_H

#include <Wire.h>
#include <RTClib.h>

// DS3231 RTC on its own I2C bus (SDA=22, SCL=21)
extern RTC_DS3231 rtc;

void initializeRTC();     // Initialize RTC
DateTime getCurrentRTC(); // Current RTC time (2000-01-01 if RTC missing)
bool isRTCAvailable();    // True if the RTC module was detected

#endif
