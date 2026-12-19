#include "ConfigPortal.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include "CredentialStore.h"
#include "AzaanTimes.h"
#include "DFPlayerManager.h"
#include "config.h"
#include "secrets.h"

// One web server serves the settings page on both interfaces:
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

static String htmlEscape(const String &in)
{
  String out;
  out.reserve(in.length() + 8);
  for (size_t i = 0; i < in.length(); i++)
  {
    char c = in[i];
    switch (c)
    {
    case '&': out += F("&amp;"); break;
    case '<': out += F("&lt;"); break;
    case '>': out += F("&gt;"); break;
    case '"': out += F("&quot;"); break;
    case '\'': out += F("&#39;"); break;
    default: out += c;
    }
  }
  return out;
}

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

static String pageHeader(const String &title)
{
  return String(F("<!doctype html><html><head><meta charset='utf-8'>"
                  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                  "<title>Azaan Setup</title><style>"
                  "body{font-family:sans-serif;max-width:480px;margin:0 auto;padding:16px;background:#f4f4f4;color:#222}"
                  "h1{font-size:1.4em}h2{font-size:1.1em;margin-top:24px}"
                  ".card{background:#fff;border-radius:8px;padding:12px 16px;margin:12px 0;box-shadow:0 1px 3px #0002}"
                  "input{width:100%;box-sizing:border-box;padding:10px;margin:6px 0 12px;font-size:1em;border:1px solid #bbb;border-radius:6px}"
                  "input[type=range]{padding:0;border:0}"
                  "button{padding:10px 16px;font-size:1em;border:0;border-radius:6px;background:#1a7f5a;color:#fff;cursor:pointer;margin:2px 4px 2px 0}"
                  "button.sec{background:#888}button.del{background:#c0392b;padding:6px 10px;font-size:.9em}"
                  ".net{display:block;width:100%;text-align:left;background:#eef;color:#222;margin:4px 0}"
                  ".row{display:flex;justify-content:space-between;align-items:center;padding:6px 0;border-bottom:1px solid #eee}"
                  ".ok{color:#1a7f5a}small{color:#666}"
                  "</style></head><body><h1>")) +
         title + F("</h1>");
}

static void handleRoot()
{
  if (!authorize())
    return;

  String html = pageHeader(F("&#x1F54C; Azaan Setup"));

  // Status
  html += F("<div class='card'><b>WiFi:</b> ");
  if (WiFi.status() == WL_CONNECTED)
  {
    html += F("<span class='ok'>connected to ");
    html += htmlEscape(WiFi.SSID());
    html += F("</span><br><small>On your home WiFi this page is at <b>http://" MDNS_HOSTNAME ".local</b> or <b>http://");
    html += WiFi.localIP().toString();
    html += F("</b></small>");
  }
  else
  {
    html += F("not connected");
  }
  html += F("</div>");

  // Volume
  int vol = getVolumeLevel();
  html += F("<h2>Volume</h2><div class='card'><form method='POST' action='/volume'>"
            "<label>Level: <b id='vv'>");
  html += String(vol);
  html += F("</b> / 30<input type='range' name='v' min='0' max='30' value='");
  html += String(vol);
  html += F("' oninput=\"document.getElementById('vv').textContent=this.value\"></label>"
            "<button type='submit'>Save volume</button></form>"
            "<form method='POST' action='/test' style='display:inline'><button class='sec' type='submit'>&#x25B6; Play test</button></form>"
            "<form method='POST' action='/stop' style='display:inline'><button class='sec' type='submit'>&#x25A0; Stop</button></form>"
            "<br><small>Play test plays the Dhuhr Azaan so you can hear the level.</small></div>");

  // Ramadan mode
  bool ramadan = isRamadanMode();
  html += F("<h2>Ramadan mode</h2><div class='card'><b>Currently: ");
  html += ramadan ? F("<span class='ok'>ON</span>") : F("OFF");
  html += F("</b><br><small>When ON: Suhoor alarm before Fajr, and Iftar track at Maghrib followed by the Azaan. "
            "When OFF: only the five Azaans.</small><br><br><form method='POST' action='/ramadan'>");
  html += ramadan ? F("<input type='hidden' name='on' value='0'><button class='sec' type='submit'>Turn OFF</button>")
                  : F("<input type='hidden' name='on' value='1'><button type='submit'>Turn ON</button>");
  html += F("</form></div>");

  // Add network
  html += F("<h2>Add or update a WiFi network</h2><div class='card'>"
            "<small>Tap a network to select it:</small>");
  int n = WiFi.scanNetworks();
  for (int i = 0; i < n && i < 12; i++)
  {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0)
      continue;
    String esc = htmlEscape(ssid);
    html += "<button type='button' class='net' data-s=\"" + esc +
            "\" onclick=\"document.getElementById('ssid').value=this.dataset.s;document.getElementById('pw').focus()\">" +
            esc + " <small>(" + String(WiFi.RSSI(i)) + " dBm)</small></button>";
  }
  WiFi.scanDelete();
  html += F("<form method='POST' action='/save'>"
            "<label>Network name (SSID)<input id='ssid' name='ssid' required maxlength='32'></label>"
            "<label>Password<input id='pw' name='password' type='password' maxlength='64'></label>"
            "<button type='submit'>Save network</button></form></div>");

  // Saved networks
  StoredNetwork nets[MAX_STORED_NETWORKS];
  int count = loadStoredNetworks(nets);
  html += F("<h2>Saved networks</h2><div class='card'>");
  if (count == 0)
  {
    html += F("<small>None saved here yet (built-in networks from secrets.h are still used).</small>");
  }
  for (int i = 0; i < count; i++)
  {
    html += "<div class='row'><span>" + htmlEscape(nets[i].ssid) + "</span>"
            "<form method='POST' action='/delete' style='margin:0'>"
            "<input type='hidden' name='i' value='" + String(i) + "'>"
            "<button class='del' type='submit'>Remove</button></form></div>";
  }
  html += F("</div>");

  // API key
  html += F("<h2>Aladhan API key</h2><div class='card'><small>Currently using: ");
  html += hasCustomAladhanApiKey() ? F("key saved here") : F("built-in key");
  html += F("</small><form method='POST' action='/apikey'>"
            "<input name='key' placeholder='New key (leave empty to use built-in)' maxlength='64'>"
            "<button type='submit'>Save key</button></form></div>");

  // Restart
  html += F("<h2>Restart</h2><div class='card'><small>Needed after changing WiFi networks. "
            "Volume and Ramadan mode apply immediately.</small><br><br>"
            "<form method='POST' action='/restart'><button type='submit'>Finish &amp; restart</button></form></div>"
            "</body></html>");

  server.send(200, "text/html", html);
}

static void sendMessage(const String &msg, bool backLink = true)
{
  String html = pageHeader(F("Azaan Setup"));
  html += "<div class='card'>" + msg + "</div>";
  if (backLink)
  {
    html += F("<a href='/'><button class='sec'>Back</button></a>");
  }
  html += F("</body></html>");
  server.send(200, "text/html", html);
}

static void redirectHome()
{
  server.sendHeader("Location", "/");
  server.send(303);
}

static void handleSave()
{
  if (!authorize())
    return;
  String ssid = server.arg("ssid");
  String password = server.arg("password");
  ssid.trim();

  if (ssid.length() == 0 || ssid.length() > 32 || password.length() > 64 ||
      (password.length() > 0 && password.length() < 8))
  {
    sendMessage(F("&#x274C; Invalid input. SSID is required and the password must be 8-64 characters (or empty for open networks)."));
    return;
  }

  addStoredNetwork(ssid, password);
  Serial.println("Settings: saved WiFi network " + ssid);
  sendMessage("&#x2705; Saved <b>" + htmlEscape(ssid) + "</b>.<br><br>Add another network, or go back and tap <b>Finish &amp; restart</b>.");
}

static void handleDelete()
{
  if (!authorize())
    return;
  removeStoredNetwork(server.arg("i").toInt());
  redirectHome();
}

static void handleApiKey()
{
  if (!authorize())
    return;
  String k = server.arg("key");
  k.trim();
  setAladhanApiKey(k);
  Serial.println(k.length() ? "Settings: saved new Aladhan API key" : "Settings: reverted to built-in Aladhan API key");
  sendMessage(k.length() ? F("&#x2705; API key saved.") : F("&#x2705; Using the built-in API key."));
}

static void handleRamadan()
{
  if (!authorize())
    return;
  setRamadanMode(server.arg("on") == "1");
  redirectHome();
}

static void handleVolume()
{
  if (!authorize())
    return;
  setVolumeLevel(constrain(server.arg("v").toInt(), 0, 30));
  redirectHome();
}

static void handleTest()
{
  if (!authorize())
    return;
  Serial.println("Settings: test playback");
  playAzaan(TRACK_DHUHR);
  redirectHome();
}

static void handleStop()
{
  if (!authorize())
    return;
  stopPlayback();
  redirectHome();
}

static void handleRestart()
{
  if (!authorize())
    return;
  sendMessage(F("&#x1F504; Restarting&hellip; The device will now connect to your WiFi. You can close this page."), false);
  Serial.println("Settings: restart requested");
  delay(1500);
  ESP.restart();
}

// On the hotspot, any unknown URL (phones' captive-portal checks) -> redirect to the setup page.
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

  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/delete", HTTP_POST, handleDelete);
  server.on("/apikey", HTTP_POST, handleApiKey);
  server.on("/ramadan", HTTP_POST, handleRamadan);
  server.on("/volume", HTTP_POST, handleVolume);
  server.on("/test", HTTP_POST, handleTest);
  server.on("/stop", HTTP_POST, handleStop);
  server.on("/restart", HTTP_POST, handleRestart);
  server.onNotFound(handleNotFound);
  server.begin();

  if (MDNS.begin(MDNS_HOSTNAME))
  {
    MDNS.addService("http", "tcp", 80);
    Serial.println("Settings page: http://" MDNS_HOSTNAME ".local");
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
  if (WiFi.status() != WL_CONNECTED)
  {
    // Home WiFi is down: stop reconnect attempts while the hotspot is open. They make the
    // radio hop channels, which drops the phone connected to the hotspot.
    WiFi.setAutoReconnect(false);
    WiFi.disconnect();
  }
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
  WiFi.setAutoReconnect(true); // maintainWiFiConnection() rescans and reconnects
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
