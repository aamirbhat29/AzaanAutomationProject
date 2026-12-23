#include "ConfigPortal.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include "Api.h"
#include "CredentialStore.h"
#include "config.h"
#include "secrets.h"
#include "web_ui.h" // generated from docs/index.html by scripts/embed_web_ui.py

// One web server serves the app (GET /) and its API (POST /api) on both interfaces:
//  - the "Azaan-Setup" hotspot (when open): no login needed, the hotspot password protects it
//  - the home WiFi at http://azaan.local (always): login required
static WebServer server(80);
static DNSServer dnsServer;
static bool serverStarted = false;
static bool portalActive = false;
static unsigned long lastPortalActivity = 0;

// BOOT button long-press detection (only reachable with the case open)
static unsigned long buttonPressedSince = 0;
static bool buttonHandled = false;

// Quick-restart detection
static bool quickRestartCleared = false;

static bool requestFromHotspot()
{
  return portalActive && server.client().localIP() == WiFi.softAPIP();
}

// Hotspot clients are already authenticated by the hotspot password.
// Home-network clients must log in (user SETTINGS_USERNAME, password = hotspot password).
static bool authorize()
{
  lastPortalActivity = millis();
  if (requestFromHotspot())
  {
    return true;
  }
  if (!server.authenticate(SETTINGS_USERNAME, PORTAL_AP_PASSWORD))
  {
    server.requestAuthentication(BASIC_AUTH, "Azaan settings");
    return false;
  }
  return true;
}

static void handleRoot()
{
  if (!authorize())
    return;
  server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html", (const char *)WEB_UI_GZ, WEB_UI_GZ_LEN);
}

static void handleApi()
{
  if (!authorize())
    return;
  // Requiring a JSON content type means other websites can't silently post
  // commands to the device from your browser (browsers block that cross-site).
  if (!server.header("Content-Type").startsWith("application/json"))
  {
    server.send(415, "application/json", "{\"ok\":false,\"error\":\"Content-Type must be application/json\"}");
    return;
  }
  String reply = handleApiRequest(server.arg("plain"));
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", reply);
}

// On the hotspot, any unknown URL (phones' captive-portal checks) -> redirect to the app.
static void handleNotFound()
{
  if (requestFromHotspot())
  {
    server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/");
    server.send(302);
    return;
  }
  server.send(404, "text/plain", "Not found");
}

void startSettingsServer()
{
  if (serverStarted)
  {
    return;
  }

  const char *headers[] = {"Content-Type"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api", HTTP_POST, handleApi);
  server.onNotFound(handleNotFound);
  server.begin();

  if (MDNS.begin(MDNS_HOSTNAME))
  {
    MDNS.addService("http", "tcp", 80);
    Serial.println("Settings app: http://" MDNS_HOSTNAME ".local");
  }
  else
  {
    Serial.println("⚠ mDNS failed to start - use the IP address instead");
  }

  serverStarted = true;
}

void startConfigPortal()
{
  startSettingsServer();

  if (portalActive)
  {
    lastPortalActivity = millis();
    return;
  }

  Serial.println("=== Starting WiFi setup hotspot ===");
  WiFi.mode(WIFI_AP_STA); // keep the normal WiFi connection running alongside the hotspot
  WiFi.softAP(PORTAL_AP_NAME, PORTAL_AP_PASSWORD);
  delay(100);

  dnsServer.start(53, "*", WiFi.softAPIP());

  portalActive = true;
  lastPortalActivity = millis();

  Serial.printf("Hotspot \"%s\" is up. Join it and open http://%s\n",
                PORTAL_AP_NAME, WiFi.softAPIP().toString().c_str());
}

static void stopConfigPortal()
{
  Serial.println("Closing WiFi setup hotspot (timed out)");
  dnsServer.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  portalActive = false;
}

int registerBootForQuickRestart()
{
  int count = incrementQuickRestartCount();
  Serial.printf("Quick restart count: %d/%d\n", count, QUICK_RESTARTS_FOR_HOTSPOT);
  if (count >= QUICK_RESTARTS_FOR_HOTSPOT)
  {
    clearQuickRestartCount();
    quickRestartCleared = true;
  }
  return count;
}

static void checkSetupButton()
{
  if (digitalRead(CONFIG_BUTTON_PIN) == LOW)
  {
    if (buttonPressedSince == 0)
    {
      buttonPressedSince = millis();
    }
    else if (!buttonHandled && millis() - buttonPressedSince >= CONFIG_BUTTON_HOLD_MS)
    {
      buttonHandled = true;
      Serial.println("BOOT button held - opening setup hotspot");
      startConfigPortal();
    }
  }
  else
  {
    buttonPressedSince = 0;
    buttonHandled = false;
  }
}

void handleConfigPortal()
{
  static bool buttonInit = false;
  if (!buttonInit)
  {
    pinMode(CONFIG_BUTTON_PIN, INPUT_PULLUP);
    buttonInit = true;
  }
  checkSetupButton();

  // Device has been running a while: this boot was not a "quick restart".
  if (!quickRestartCleared && millis() >= QUICK_RESTART_WINDOW_MS)
  {
    clearQuickRestartCount();
    quickRestartCleared = true;
  }

  if (serverStarted)
  {
    server.handleClient();
  }

  if (!portalActive)
  {
    return;
  }

  dnsServer.processNextRequest();

  if (millis() - lastPortalActivity >= CONFIG_PORTAL_TIMEOUT_MS)
  {
    stopConfigPortal();
  }
}

bool isConfigPortalActive()
{
  return portalActive;
}
