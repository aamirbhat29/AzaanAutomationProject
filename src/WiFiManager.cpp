#include "WiFiManager.h"
#include <WiFi.h>
#include "LEDManager.h"
#include "config.h"
#include "CredentialStore.h"
#include "ConfigPortal.h"
#include "WifiLogic.h"

// Non-blocking connection state machine:
//   IDLE -> (disconnected, retry due) -> SCANNING -> CONNECTING (each candidate in turn) -> IDLE
enum WifiState
{
  WS_IDLE,
  WS_SCANNING,
  WS_CONNECTING
};

static WifiState state = WS_IDLE;
static unsigned long lastAttemptEnd = 0;
static unsigned long connectStarted = 0;
static bool reconnectRequested = false;

static StoredNetwork nets[MAX_STORED_NETWORKS];
static int netCount = 0;
static int candidates[MAX_STORED_NETWORKS];
static int candidateCount = 0;
static int candidatePos = 0;

// Read scan results into candidate order. Returns number of candidates.
static int buildCandidatesFromScan(int scanCount, bool log)
{
  netCount = loadStoredNetworks(nets);
  int rssi[MAX_STORED_NETWORKS];
  for (int i = 0; i < netCount; i++)
    rssi[i] = WIFI_NOT_VISIBLE;

  if (log)
    Serial.printf("Visible networks (2.4 GHz only): %d\n", scanCount < 0 ? 0 : scanCount);
  for (int s = 0; s < scanCount; s++)
  {
    String ssid = WiFi.SSID(s);
    int r = WiFi.RSSI(s);
    if (log && s < 15)
      Serial.printf("  %4d dBm  ch%-2d  %s\n", r, WiFi.channel(s), ssid.c_str());
    for (int i = 0; i < netCount; i++)
    {
      if (nets[i].ssid == ssid && r > rssi[i])
        rssi[i] = r; // same name on several access points: keep the strongest
    }
  }
  WiFi.scanDelete();

  candidateCount = orderWifiCandidates(rssi, netCount, WIFI_MIN_GOOD_RSSI, candidates);
  candidatePos = 0;
  if (log)
  {
    Serial.print("Saved networks in preference order:");
    for (int i = 0; i < netCount; i++)
      Serial.printf(" %d.%s%s", i + 1, nets[i].ssid.c_str(), rssi[i] == WIFI_NOT_VISIBLE ? "(not seen)" : "");
    Serial.println();
  }
  return candidateCount;
}

static void beginCandidate()
{
  const StoredNetwork &n = nets[candidates[candidatePos]];
  Serial.printf("Connecting to %s...\n", n.ssid.c_str());
  WiFi.disconnect();
  WiFi.begin(n.ssid.c_str(), n.password.c_str());
  connectStarted = millis();
}

static void logConnected()
{
  Serial.printf("✓ WiFi connected to %s, IP %s, signal %d dBm\n",
                WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), WiFi.RSSI());
}

bool setupWiFi()
{
  Serial.println("=== WiFi Setup ===");
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false); // we reconnect ourselves, following the preference order
  WiFi.persistent(false);       // don't let the WiFi driver store credentials in flash

  if (loadStoredNetworks(nets) == 0)
  {
    Serial.println("✗ No WiFi networks saved - use the Azaan-Setup hotspot or the app to add one");
    setWiFiStatus(false);
    lastAttemptEnd = millis();
    return false;
  }

  for (int round = 1; round <= 2; round++)
  {
    int n = WiFi.scanNetworks();
    if (buildCandidatesFromScan(n, true) == 0)
    {
      Serial.println("None of the saved networks are visible.");
      delay(1000);
      continue;
    }
    for (candidatePos = 0; candidatePos < candidateCount; candidatePos++)
    {
      beginCandidate();
      while (millis() - connectStarted < WIFI_CONNECT_TIMEOUT_MS)
      {
        if (WiFi.status() == WL_CONNECTED)
        {
          logConnected();
          setWiFiStatus(true);
          return true;
        }
        delay(100);
      }
      Serial.println("  failed");
    }
  }

  WiFi.disconnect();
  Serial.println("✗ Could not connect to any saved WiFi network. Continuing offline.");
  setWiFiStatus(false);
  lastAttemptEnd = millis();
  return false;
}

void requestWiFiReconnect()
{
  reconnectRequested = true;
}

void maintainWiFiConnection()
{
  static bool wasConnected = true;
  bool connected = (WiFi.status() == WL_CONNECTED);

  // Don't scan or hop channels while a phone is using the setup hotspot.
  bool phoneOnHotspot = isConfigPortalActive() && WiFi.softAPgetStationNum() > 0;

  switch (state)
  {
  case WS_IDLE:
    if (connected && !reconnectRequested)
    {
      if (!wasConnected)
        logConnected();
      wasConnected = true;
      setWiFiStatus(true);
      return;
    }
    if (wasConnected && !connected)
    {
      Serial.println("WiFi disconnected, will keep retrying...");
    }
    wasConnected = connected;

    if (phoneOnHotspot)
      return;
    if (reconnectRequested || millis() - lastAttemptEnd >= WIFI_RETRY_INTERVAL_MS)
    {
      if (reconnectRequested)
        Serial.println("Reconnecting using the preferred network order...");
      reconnectRequested = false;
      if (!connected)
        WiFi.disconnect(); // stop any half-finished connect attempt so the scan can run
      WiFi.scanNetworks(true); // async
      state = WS_SCANNING;
    }
    return;

  case WS_SCANNING:
  {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING)
      return;
    if (n < 0 || buildCandidatesFromScan(n, false) == 0)
    {
      WiFi.scanDelete();
      lastAttemptEnd = millis();
      state = WS_IDLE;
      return;
    }
    // Already on the most preferred visible network? Nothing to do.
    if (connected && WiFi.SSID() == nets[candidates[0]].ssid)
    {
      lastAttemptEnd = millis();
      state = WS_IDLE;
      return;
    }
    beginCandidate();
    state = WS_CONNECTING;
    return;
  }

  case WS_CONNECTING:
    if (WiFi.status() == WL_CONNECTED)
    {
      logConnected();
      setWiFiStatus(true);
      wasConnected = true;
      lastAttemptEnd = millis();
      state = WS_IDLE;
      return;
    }
    if (millis() - connectStarted >= WIFI_CONNECT_TIMEOUT_MS)
    {
      Serial.printf("  could not connect to %s\n", nets[candidates[candidatePos]].ssid.c_str());
      candidatePos++;
      if (candidatePos < candidateCount && !phoneOnHotspot)
      {
        beginCandidate();
      }
      else
      {
        lastAttemptEnd = millis();
        state = WS_IDLE;
      }
    }
    return;
  }
}

String wifiStateText()
{
  if (state == WS_CONNECTING && candidatePos < candidateCount)
    return "connecting " + nets[candidates[candidatePos]].ssid;
  if (state == WS_SCANNING)
    return "scanning";
  return WiFi.status() == WL_CONNECTED ? "connected" : "offline";
}
