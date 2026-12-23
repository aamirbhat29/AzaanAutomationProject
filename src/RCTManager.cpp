#include "RCTManager.h"
#include <Wire.h>
#include <RTClib.h>

// RTC uses a SECOND I2C bus with swapped pins (22=SDA, 21=SCL)
TwoWire I2C_RTC = TwoWire(1);
RTC_DS3231 rtc;

static bool rtcAvailable = false;

void initializeRTC()
{
  Serial.println("Initializing RTC on I2C bus with SDA=22, SCL=21...");

  I2C_RTC.begin(22, 21); // SDA=22, SCL=21 (swapped from LCD's 21/22)
  delay(100);

  if (!rtc.begin(&I2C_RTC))
  {
    Serial.println("⚠ RTC not detected");
    rtcAvailable = false;
    return;
  }

  rtcAvailable = true;
  Serial.println("✓ RTC module detected and working!");

  DateTime now = rtc.now();
  Serial.printf("RTC Time: %04d-%02d-%02d %02d:%02d:%02d\n",
                now.year(), now.month(), now.day(), now.hour(), now.minute(), now.second());

  if (rtc.lostPower())
  {
    Serial.println("⚠ RTC lost power - time may be incorrect");
    Serial.println("RTC will be synced with NTP when WiFi connects");
  }
}

DateTime getCurrentRTC()
{
  if (!rtcAvailable)
  {
    return DateTime(2000, 1, 1, 0, 0, 0);
  }
  return rtc.now();
}

bool isRTCAvailable()
{
  return rtcAvailable;
}
