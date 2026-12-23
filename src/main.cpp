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
#include "ConfigPortal.h"
#include "config.h"
#include "CredentialStore.h"
#include "Api.h"
#include "BleManager.h"

unsigned long lastLCDUpdateTime = 0;
unsigned long lastAzaanCheckTime = 0;

void setup()
{
  Serial.begin(115200);
  Serial.println("\n\n=== ESP32 Azaan System Starting ===");

  // Count quick restarts first, before anything slow (see ConfigPortal.h)
  int quickRestarts = registerBootForQuickRestart();
  bool openHotspot = quickRestarts >= QUICK_RESTARTS_FOR_HOTSPOT;

  initializeLCD();
  displayMessage("Welcome...");
  if (openHotspot)
  {
    lcd.setCursor(0, 1);
    lcd.print("Opening setup...");
  }
  else if (quickRestarts == QUICK_RESTARTS_FOR_HOTSPOT - 1)
  {
    lcd.setCursor(0, 1);
    lcd.print("Again for setup"); // hint: one more quick reset opens the hotspot (16-char LCD)
  }
  delay(1000);

  initializeRTC();
  loadAzaanSettings();
  ensureNetworksSeeded();
  beginLEDManager();
  initializeDHT();

  // Connect to Wi-Fi
  displayMessage("WiFi...");
  bool wifiOk = setupWiFi();
  startSettingsServer(); // http://azaan.local on the home WiFi

  if (wifiOk)
  {
    // Show WiFi name and the settings page address (for phones that don't support .local)
    displayMessage("WiFi: " + WiFi.SSID());
    lcd.setCursor(0, 1);
    lcd.print(WiFi.localIP().toString());
    delay(3000);
  }

  if (!wifiOk || openHotspot)
  {
    // Open the setup hotspot so WiFi can be fixed from a phone. Prayers keep working meanwhile.
    if (!wifiOk)
    {
      displayMessage("WiFi Failed");
      delay(2000);
    }
    startConfigPortal();
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Setup hotspot:");
    lcd.setCursor(0, 1);
    lcd.print(PORTAL_AP_NAME);
    delay(4000);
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

  setupBle();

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
  handleConfigPortal();
  handleBle();
  handleApiDeferred();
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
