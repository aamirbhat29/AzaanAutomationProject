#include "WiFiManager.h"
#include <WiFi.h>
#include <WiFiMulti.h>
#include "LEDManager.h"
#include "config.h"
#include "secrets.h" // WiFi credentials (local, gitignored) - see secrets.example.h

WiFiMulti wifiMulti;
static unsigned long lastReconnectAttempt = 0;

static void setupWiFiNetworks()
{
  for (const WiFiCredential &net : WIFI_NETWORKS)
  {
    wifiMulti.addAP(net.ssid, net.password);
  }
}

void setupWiFi()
{
  Serial.println("=== WiFi Multi-Network Setup ===");

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  setupWiFiNetworks();

  Serial.println("Scanning for available networks...");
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
      return;
    }

    Serial.println("Failed, retrying...");
    delay(2000);
  }

  Serial.println("\n✗ Failed to connect to any WiFi network");
  Serial.println("Continuing in offline mode...");
  setWiFiStatus(false);
  lastReconnectAttempt = millis();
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

  if (millis() - lastReconnectAttempt >= WIFI_RETRY_INTERVAL_MS)
  {
    lastReconnectAttempt = millis();
    Serial.println("Rescanning WiFi networks...");
    wifiMulti.run(5000);
  }
}
