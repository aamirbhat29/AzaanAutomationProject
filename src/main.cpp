#include <Arduino.h>
#include <WiFi.h>
#include "WiFiManager.h"
#include "AzaanTimes.h"
#include "TimeManager.h"
#include "LCDManager.h"
#include "DFPlayerManager.h"
#include "RCTManager.h"
#include "DHT11Sensor.h"
#include "LEDManager.h"

unsigned long lastLCDUpdateTime = 0;
unsigned long lastAzaanCheckTime = 0;

void setup()
{
  Serial.begin(115200);
  Serial.println("\n\n=== ESP32 Azaan System Starting ===");

  initializeLCD();
  displayMessage("Welcome...");
  delay(1000);

  initializeRTC();
  beginLEDManager();
  initializeDHT();

  // Connect to Wi-Fi
  displayMessage("WiFi...");
  setupWiFi();

  if (WiFi.status() == WL_CONNECTED)
  {
    displayMessage("WiFi: " + WiFi.SSID());
    delay(3000); // Show WiFi name for 3 seconds
  }
  else
  {
    displayMessage("WiFi Failed");
    delay(2000);
  }

  // Sync time with NTP
  displayMessage("Time Sync...");
  syncTimeWithMultipleServers();
  if (timeSynced)
  {
    displayMessage("Time Synced!");
    Serial.println("✓ Time synchronized successfully");
  }
  else
  {
    displayMessage("RTC Fallback");
    Serial.println("⚠ Using RTC time");
  }
  delay(1500);

  displayMessage("Audio Init...");
  setupDFPlayer();
  delay(1000);

  // Fetch prayer times on boot (retried from loop() if this fails)
  displayMessage("Get Prayers...");
  Serial.println("\n=== Fetching Prayer Times on Boot ===");
  if (!fetchPrayerTimes())
  {
    Serial.println("⚠ Boot fetch failed - using default times, will retry every few minutes");
  }
  delay(2000);

  lcd.clear();
  Serial.println("=== Setup Complete ===");
  Serial.println("Entering main loop...\n");
}

void loop()
{
  handleWifiLEDState();
  maintainWiFiConnection();
  handleTimeSync();
  handlePrayerTimesRefresh();

  unsigned long currentMillis = millis();

  // Update LCD every second
  if (currentMillis - lastLCDUpdateTime >= 1000)
  {
    lastLCDUpdateTime = currentMillis;
    displayTime(getCurrentTime());
    displayDHT11Data();
  }

  // Check for Azaan every 10 seconds
  if (currentMillis - lastAzaanCheckTime >= 10000)
  {
    lastAzaanCheckTime = currentMillis;
    checkAndTriggerAzaan();
  }
}
