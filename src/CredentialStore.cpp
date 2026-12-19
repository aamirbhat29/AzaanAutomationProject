#include "CredentialStore.h"
#include <Preferences.h>
#include "secrets.h"
#include "config.h"

static const char *NVS_NAMESPACE = "azaan";

static String key(const char *prefix, int i)
{
  return String(prefix) + String(i);
}

// Opened read-write so the namespace is created on first use (avoids NOT_FOUND logs).
static void openPrefs(Preferences &prefs)
{
  prefs.begin(NVS_NAMESPACE, false);
}

// ---------- WiFi networks (ordered, first = preferred) ----------

int loadStoredNetworks(StoredNetwork out[MAX_STORED_NETWORKS])
{
  Preferences prefs;
  openPrefs(prefs);
  int count = prefs.isKey("n") ? constrain(prefs.getInt("n", 0), 0, MAX_STORED_NETWORKS) : 0;
  for (int i = 0; i < count; i++)
  {
    out[i].ssid = prefs.getString(key("s", i).c_str(), "");
    out[i].password = prefs.getString(key("p", i).c_str(), "");
  }
  prefs.end();
  return count;
}

static void saveAll(const StoredNetwork nets[], int count)
{
  Preferences prefs;
  openPrefs(prefs);
  for (int i = 0; i < MAX_STORED_NETWORKS; i++)
  {
    if (i < count)
    {
      prefs.putString(key("s", i).c_str(), nets[i].ssid);
      prefs.putString(key("p", i).c_str(), nets[i].password);
    }
    else
    {
      if (prefs.isKey(key("s", i).c_str()))
        prefs.remove(key("s", i).c_str());
      if (prefs.isKey(key("p", i).c_str()))
        prefs.remove(key("p", i).c_str());
    }
  }
  prefs.putInt("n", count);
  prefs.end();
}

static int findNetwork(const StoredNetwork nets[], int count, const String &ssid)
{
  for (int i = 0; i < count; i++)
  {
    if (nets[i].ssid == ssid)
      return i;
  }
  return -1;
}

void ensureNetworksSeeded()
{
  Preferences prefs;
  openPrefs(prefs);
  bool seeded = prefs.isKey("seeded");
  prefs.end();
  if (seeded)
  {
    return;
  }

  // Keep anything saved by an earlier firmware, then add the built-ins after it.
  StoredNetwork nets[MAX_STORED_NETWORKS];
  int count = loadStoredNetworks(nets);
  for (const WiFiCredential &net : WIFI_NETWORKS)
  {
    if (strlen(net.ssid) > 0 && count < MAX_STORED_NETWORKS && findNetwork(nets, count, net.ssid) < 0)
    {
      nets[count].ssid = net.ssid;
      nets[count].password = net.password;
      count++;
    }
  }
  saveAll(nets, count);

  openPrefs(prefs);
  prefs.putBool("seeded", true);
  prefs.end();
  Serial.printf("WiFi network list initialised with %d network(s) from secrets.h\n", count);
}

bool addStoredNetwork(const String &ssid, const String &password)
{
  StoredNetwork nets[MAX_STORED_NETWORKS];
  int count = loadStoredNetworks(nets);
  int i = findNetwork(nets, count, ssid);
  if (i >= 0)
  {
    nets[i].password = password; // update existing, keep its position
    saveAll(nets, count);
    return true;
  }
  if (count >= MAX_STORED_NETWORKS)
  {
    return false;
  }
  nets[count].ssid = ssid;
  nets[count].password = password;
  saveAll(nets, count + 1);
  return true;
}

bool removeStoredNetwork(const String &ssid)
{
  StoredNetwork nets[MAX_STORED_NETWORKS];
  int count = loadStoredNetworks(nets);
  int index = findNetwork(nets, count, ssid);
  if (index < 0)
  {
    return false;
  }
  for (int i = index + 1; i < count; i++)
  {
    nets[i - 1] = nets[i];
  }
  saveAll(nets, count - 1);
  return true;
}

bool moveStoredNetwork(const String &ssid, int delta)
{
  StoredNetwork nets[MAX_STORED_NETWORKS];
  int count = loadStoredNetworks(nets);
  int i = findNetwork(nets, count, ssid);
  int j = i + delta;
  if (i < 0 || j < 0 || j >= count)
  {
    return false;
  }
  StoredNetwork tmp = nets[i];
  nets[i] = nets[j];
  nets[j] = tmp;
  saveAll(nets, count);
  return true;
}

bool preferStoredNetwork(const String &ssid)
{
  StoredNetwork nets[MAX_STORED_NETWORKS];
  int count = loadStoredNetworks(nets);
  int index = findNetwork(nets, count, ssid);
  if (index < 0)
  {
    return false;
  }
  StoredNetwork top = nets[index];
  for (int i = index; i > 0; i--)
  {
    nets[i] = nets[i - 1];
  }
  nets[0] = top;
  saveAll(nets, count);
  return true;
}

// ---------- API key ----------

String getAladhanApiKey()
{
  Preferences prefs;
  openPrefs(prefs);
  String k = prefs.isKey("apikey") ? prefs.getString("apikey", "") : String("");
  prefs.end();
  return k.length() > 0 ? k : String(ALADHAN_API_KEY);
}

bool hasCustomAladhanApiKey()
{
  Preferences prefs;
  openPrefs(prefs);
  bool has = prefs.isKey("apikey") && prefs.getString("apikey", "").length() > 0;
  prefs.end();
  return has;
}

void setAladhanApiKey(const String &k)
{
  Preferences prefs;
  openPrefs(prefs);
  if (k.length() > 0)
  {
    prefs.putString("apikey", k);
  }
  else if (prefs.isKey("apikey"))
  {
    prefs.remove("apikey");
  }
  prefs.end();
}

// ---------- Ramadan / prayers / volume ----------

bool getSavedRamadanMode()
{
  Preferences prefs;
  openPrefs(prefs);
  bool on = prefs.isKey("ramadan") ? prefs.getBool("ramadan", RAMADAN_MODE_DEFAULT) : RAMADAN_MODE_DEFAULT;
  prefs.end();
  return on;
}

void saveRamadanMode(bool on)
{
  Preferences prefs;
  openPrefs(prefs);
  prefs.putBool("ramadan", on);
  prefs.end();
}

uint8_t getSavedPrayerMask()
{
  Preferences prefs;
  openPrefs(prefs);
  uint8_t mask = prefs.isKey("pmask") ? prefs.getUChar("pmask", 0x1F) : 0x1F;
  prefs.end();
  return mask & 0x1F;
}

void savePrayerMask(uint8_t mask)
{
  Preferences prefs;
  openPrefs(prefs);
  prefs.putUChar("pmask", mask & 0x1F);
  prefs.end();
}

int getSavedVolume()
{
  Preferences prefs;
  openPrefs(prefs);
  int v = prefs.isKey("volume") ? prefs.getInt("volume", DFPLAYER_VOLUME) : DFPLAYER_VOLUME;
  prefs.end();
  return constrain(v, 0, 30);
}

void saveVolume(int volume)
{
  Preferences prefs;
  openPrefs(prefs);
  prefs.putInt("volume", constrain(volume, 0, 30));
  prefs.end();
}

// ---------- Quick-restart counter ----------

int incrementQuickRestartCount()
{
  Preferences prefs;
  openPrefs(prefs);
  int count = (prefs.isKey("qrst") ? prefs.getInt("qrst", 0) : 0) + 1;
  prefs.putInt("qrst", count);
  prefs.end();
  return count;
}

void clearQuickRestartCount()
{
  Preferences prefs;
  openPrefs(prefs);
  if (prefs.isKey("qrst"))
  {
    prefs.remove("qrst");
  }
  prefs.end();
}
