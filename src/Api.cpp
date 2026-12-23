#include "Api.h"
#include <ArduinoJson.h>
#include <WiFi.h>
#include "AzaanTimes.h"
#include "BleManager.h"
#include "ConfigPortal.h"
#include "CredentialStore.h"
#include "DFPlayerManager.h"
#include "TimeManager.h"
#include "WiFiManager.h"
#include "config.h"

extern float currentTemp; // LCDManager.cpp
extern float currentHumidity;
extern bool dhtValid;

static unsigned long restartAt = 0;

static const char *const TRACK_LABELS[8] = {
    "", "Fajr", "Dhuhr", "Asr", "Iftar", "Maghrib", "Isha", "Suhoor alarm"};

static void fillStatus(JsonObject out)
{
  JsonObject dev = out["device"].to<JsonObject>();
  dev["firmware"] = FIRMWARE_VERSION;
  dev["uptimeSec"] = millis() / 1000;
  dev["freeHeap"] = ESP.getFreeHeap();
  dev["time"] = getCurrentTime();
  dev["date"] = getCurrentDate();
  dev["timeSynced"] = timeSynced;

  JsonObject wifi = out["wifi"].to<JsonObject>();
  bool connected = WiFi.status() == WL_CONNECTED;
  wifi["state"] = wifiStateText();
  wifi["ssid"] = connected ? WiFi.SSID() : "";
  wifi["rssi"] = connected ? WiFi.RSSI() : 0;
  wifi["ip"] = connected ? WiFi.localIP().toString() : "";
  wifi["hotspot"] = isConfigPortalActive();
  wifi["bleConnected"] = isBleConnected();

  JsonObject env = out["sensor"].to<JsonObject>();
  env["valid"] = dhtValid;
  if (dhtValid)
  {
    env["tempC"] = round(currentTemp * 10) / 10.0;
    env["humidity"] = round(currentHumidity);
  }

  JsonObject pr = out["prayers"].to<JsonObject>();
  JsonArray list = pr["list"].to<JsonArray>();
  for (int i = 0; i < NUM_PRAYERS; i++)
  {
    JsonObject p = list.add<JsonObject>();
    p["name"] = PRAYER_NAMES[i];
    p["today"] = todayTimes[i];
    p["tomorrow"] = tomorrowValid ? tomorrowTimes[i] : "";
    p["on"] = isPrayerEnabled(i);
  }
  UpcomingPrayer up[NUM_PRAYERS];
  getUpcomingPrayers(up);
  JsonObject next = pr["next"].to<JsonObject>();
  next["name"] = up[0].name;
  next["time"] = up[0].time;
  next["tomorrow"] = up[0].tomorrow;
  pr["lastFetch"] = getLastFetchStatus();

  JsonObject s = out["settings"].to<JsonObject>();
  s["ramadan"] = isRamadanMode();
  s["volume"] = getVolumeLevel();
  s["customApiKey"] = hasCustomAladhanApiKey();
  JsonArray tracks = s["tracks"].to<JsonArray>();
  for (int t = 1; t <= 7; t++)
    tracks.add(TRACK_LABELS[t]);
}

static void fillNetworks(JsonObject out)
{
  StoredNetwork nets[MAX_STORED_NETWORKS];
  int count = loadStoredNetworks(nets);
  String current = WiFi.status() == WL_CONNECTED ? WiFi.SSID() : "";
  JsonArray arr = out["networks"].to<JsonArray>();
  for (int i = 0; i < count; i++)
  {
    JsonObject n = arr.add<JsonObject>();
    n["ssid"] = nets[i].ssid;
    n["connected"] = (nets[i].ssid == current);
  }
  out["max"] = MAX_STORED_NETWORKS;
}

static bool fail(JsonDocument &res, const char *msg)
{
  res.clear();
  res["ok"] = false;
  res["error"] = msg;
  return false;
}

String handleApiRequest(const String &requestJson)
{
  JsonDocument req;
  JsonDocument res;
  res["ok"] = true;

  if (deserializeJson(req, requestJson))
  {
    fail(res, "invalid JSON");
  }
  else
  {
    String cmd = req["cmd"] | "";

    if (cmd == "status")
    {
      fillStatus(res.as<JsonObject>());
    }
    else if (cmd == "prayers.set")
    {
      int index = req["index"] | -1;
      if (index < 0 || index >= NUM_PRAYERS || !req["on"].is<bool>())
        fail(res, "need index 0-4 and on true/false");
      else
        setPrayerEnabled(index, req["on"].as<bool>());
    }
    else if (cmd == "ramadan.set")
    {
      if (!req["on"].is<bool>())
        fail(res, "need on true/false");
      else
        setRamadanMode(req["on"].as<bool>());
    }
    else if (cmd == "volume.set")
    {
      int level = req["level"] | -1;
      if (level < 0 || level > 30)
        fail(res, "level must be 0-30");
      else
        setVolumeLevel(level);
    }
    else if (cmd == "audio.play")
    {
      int track = req["track"] | 0;
      if (track < 1 || track > 7)
        fail(res, "track must be 1-7");
      else
        playAzaan(track);
    }
    else if (cmd == "audio.stop")
    {
      stopPlayback();
    }
    else if (cmd == "networks.list")
    {
      fillNetworks(res.as<JsonObject>());
    }
    else if (cmd == "networks.scan")
    {
      int n = WiFi.scanNetworks();
      if (n < 0)
      {
        fail(res, "WiFi is busy, try again in a few seconds");
      }
      else
      {
        StoredNetwork nets[MAX_STORED_NETWORKS];
        int count = loadStoredNetworks(nets);
        JsonArray arr = res["visible"].to<JsonArray>();
        for (int i = 0; i < n && arr.size() < 15; i++)
        {
          String ssid = WiFi.SSID(i);
          if (ssid.length() == 0)
            continue;
          bool dup = false; // several access points can share a name; list it once (strongest first)
          for (JsonObject v : arr)
            if (ssid == (const char *)v["ssid"])
              dup = true;
          if (dup)
            continue;
          JsonObject v = arr.add<JsonObject>();
          v["ssid"] = ssid;
          v["rssi"] = WiFi.RSSI(i);
          v["secure"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
          bool saved = false;
          for (int k = 0; k < count; k++)
            if (nets[k].ssid == ssid)
              saved = true;
          v["saved"] = saved;
        }
        WiFi.scanDelete();
      }
    }
    else if (cmd == "networks.add")
    {
      String ssid = req["ssid"] | "";
      String password = req["password"] | "";
      ssid.trim();
      if (ssid.length() == 0 || ssid.length() > 32)
        fail(res, "network name must be 1-32 characters");
      else if (password.length() > 64 || (password.length() > 0 && password.length() < 8))
        fail(res, "password must be 8-64 characters (or empty for an open network)");
      else if (!addStoredNetwork(ssid, password))
        fail(res, "list is full (5) - remove a network first");
      else
      {
        Serial.println("API: saved WiFi network " + ssid);
        if (WiFi.status() != WL_CONNECTED)
          requestWiFiReconnect();
        fillNetworks(res.as<JsonObject>());
      }
    }
    else if (cmd == "networks.remove")
    {
      String ssid = req["ssid"] | "";
      if (!removeStoredNetwork(ssid))
        fail(res, "network not found");
      else
        fillNetworks(res.as<JsonObject>());
    }
    else if (cmd == "networks.prefer")
    {
      String ssid = req["ssid"] | "";
      if (!preferStoredNetwork(ssid))
        fail(res, "network not found");
      else
      {
        if (WiFi.SSID() != ssid || WiFi.status() != WL_CONNECTED)
          requestWiFiReconnect();
        fillNetworks(res.as<JsonObject>());
      }
    }
    else if (cmd == "networks.move")
    {
      String ssid = req["ssid"] | "";
      int delta = req["delta"] | 0;
      if ((delta != -1 && delta != 1) || !moveStoredNetwork(ssid, delta))
        fail(res, "cannot move that network");
      else
        fillNetworks(res.as<JsonObject>());
    }
    else if (cmd == "apikey.set")
    {
      String k = req["key"] | "";
      k.trim();
      if (k.length() > 64)
        fail(res, "key too long");
      else
        setAladhanApiKey(k);
    }
    else if (cmd == "system.restart")
    {
      Serial.println("API: restart requested");
      restartAt = millis() + 1500; // reply first, restart from loop()
    }
    else
    {
      fail(res, "unknown command");
    }
  }

  // Echo the request id so the app can match replies to requests
  if (!req["id"].isNull())
    res["id"] = req["id"];

  String out;
  serializeJson(res, out);
  return out;
}

void handleApiDeferred()
{
  if (restartAt != 0 && (long)(millis() - restartAt) >= 0)
  {
    ESP.restart();
  }
}
