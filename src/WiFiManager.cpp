#include "WiFiManager.h"
#include <WiFi.h>
#include <WiFiMulti.h>
#include "LEDManager.h"
#include "config.h"
#include "secrets.h" // built-in WiFi credentials (local, gitignored) - see secrets.example.h
#include "CredentialStore.h"
#include "ConfigPortal.h"

WiFiMulti wifiMulti;
static unsigned long lastReconnectAttempt = 0;

// Networks saved from the hotspot + built-in ones from secrets.h. Returns how many.
static int setupWiFiNetworks()
{
  int count = 0;

  StoredNetwork saved[MAX_STORED_NETWORKS];
  int n = loadStoredNetworks(saved);
  for (int i = 0; i < n; i++)
  {
    if (saved[i].ssid.length() > 0)
    {
      wifiMulti.addAP(saved[i].ssid.c_str(), saved[i].password.c_str());
      Serial.println("  + " + saved[i].ssid + " (saved on device)");
      count++;
    }
  }

  for (const WiFiCredential &net : WIFI_NETWORKS)
  {
    if (strlen(net.ssid) > 0)
    {
      wifiMulti.addAP(net.ssid, net.password);
      Serial.printf("  + %s (built-in)\n", net.ssid);
      count++;
    }
  }
  return count;
}

// Diagnostic: list visible 2.4 GHz networks with signal strength (ESP32 cannot see 5 GHz).
static void logVisibleNetworks()
{
  int n = WiFi.scanNetworks();
  Serial.printf("Visible networks (2.4 GHz only): %d\n", n < 0 ? 0 : n);
  for (int i = 0; i < n && i < 15; i++)
  {
    Serial.printf("  %4d dBm  ch%-2d  %s\n", WiFi.RSSI(i), WiFi.channel(i), WiFi.SSID(i).c_str());
  }
  WiFi.scanDelete();
}

bool setupWiFi()
{
  Serial.println("=== WiFi Multi-Network Setup ===");

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  if (setupWiFiNetworks() == 0)
  {
    Serial.println("✗ No WiFi networks configured - use the Azaan-Setup hotspot to add one");
    setWiFiStatus(false);
    lastReconnectAttempt = millis();
    return false;
  }

  Serial.println("Scanning for available networks...");
  logVisibleNetworks();
  Serial.println("Will connect to strongest signal...");

  const int maxAttempts = 3;
  for (int attempt = 1; attempt <= maxAttempts; attempt++)
  {
    Serial.printf("Connection attempt %d/%d\n", attempt, maxAttempts);

    if (wifiMulti.run(10000) == WL_CONNECTED)
    {
      Serial.println("\n✓ WiFi Connected!");
      Serial.print("Connected to: ");
      Serial.println(WiFi.SSID());
      Serial.print("IP Address: ");
      Serial.println(WiFi.localIP());
      Serial.printf("Signal Strength: %d dBm\n", WiFi.RSSI());

      setWiFiStatus(true);
      return true;
    }

    Serial.println("Failed, retrying...");
    delay(2000);
  }

  Serial.println("\n✗ Failed to connect to any WiFi network");
  Serial.println("Continuing in offline mode...");
  setWiFiStatus(false);
  lastReconnectAttempt = millis();
  return false;
}

// Call from loop(). Cheap when connected; while offline it relies on the ESP32's
// auto-reconnect and only does a (blocking) network rescan every WIFI_RETRY_INTERVAL_MS,
// so the LCD and prayer checks keep running during an outage.
void maintainWiFiConnection()
{
  static bool wasConnected = true;

  if (WiFi.status() == WL_CONNECTED)
  {
    if (!wasConnected)
    {
      Serial.print("✓ WiFi reconnected to ");
      Serial.println(WiFi.SSID());
    }
    wasConnected = true;
    setWiFiStatus(true);
    return;
  }

  if (wasConnected)
  {
    Serial.println("WiFi disconnected, will keep retrying...");
    wasConnected = false;
  }

  // Scanning would disrupt phones connected to the setup hotspot, so pause rescans
  // while it is open (the ESP32's own auto-reconnect still runs).
  if (!isConfigPortalActive() && millis() - lastReconnectAttempt >= WIFI_RETRY_INTERVAL_MS)
  {
    lastReconnectAttempt = millis();
    Serial.println("Rescanning WiFi networks...");
    wifiMulti.run(5000);
  }
}
