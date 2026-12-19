#include "CredentialStore.h"
#include <Preferences.h>
#include "secrets.h"
#include "config.h"

static const char *NVS_NAMESPACE = "azaan";

static String key(const char *prefix, int i)
{
  return String(prefix) + String(i);
}

int loadStoredNetworks(StoredNetwork out[MAX_STORED_NETWORKS])
{
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false); // read-write so the namespace is created on first use (avoids NOT_FOUND log)
  int count = constrain(prefs.getInt("n", 0), 0, MAX_STORED_NETWORKS);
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
  prefs.begin(NVS_NAMESPACE, false);
  for (int i = 0; i < MAX_STORED_NETWORKS; i++)
  {
    if (i < count)
    {
      prefs.putString(key("s", i).c_str(), nets[i].ssid);
      prefs.putString(key("p", i).c_str(), nets[i].password);
    }
    else
    {
      prefs.remove(key("s", i).c_str());
      prefs.remove(key("p", i).c_str());
    }
  }
  prefs.putInt("n", count);
  prefs.end();
}

void addStoredNetwork(const String &ssid, const String &password)
{
  StoredNetwork nets[MAX_STORED_NETWORKS];
  int count = loadStoredNetworks(nets);

  for (int i = 0; i < count; i++)
  {
    if (nets[i].ssid == ssid)
    {
      nets[i].password = password; // update existing
      saveAll(nets, count);
      return;
    }
  }

  if (count == MAX_STORED_NETWORKS)
  {
    for (int i = 1; i < count; i++) // drop oldest
    {
      nets[i - 1] = nets[i];
    }
    count--;
  }
  nets[count].ssid = ssid;
  nets[count].password = password;
  saveAll(nets, count + 1);
}

void removeStoredNetwork(int index)
{
  StoredNetwork nets[MAX_STORED_NETWORKS];
  int count = loadStoredNetworks(nets);
  if (index < 0 || index >= count)
  {
    return;
  }
  for (int i = index + 1; i < count; i++)
  {
    nets[i - 1] = nets[i];
  }
  saveAll(nets, count - 1);
}

String getAladhanApiKey()
{
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false); // read-write so the namespace is created on first use (avoids NOT_FOUND log)
  String k = prefs.isKey("apikey") ? prefs.getString("apikey", "") : String("");
  prefs.end();
  return k.length() > 0 ? k : String(ALADHAN_API_KEY);
}

bool hasCustomAladhanApiKey()
{
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false); // read-write so the namespace is created on first use (avoids NOT_FOUND log)
  bool has = prefs.isKey("apikey") && prefs.getString("apikey", "").length() > 0;
  prefs.end();
  return has;
}

void setAladhanApiKey(const String &k)
{
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  if (k.length() > 0)
  {
    prefs.putString("apikey", k);
  }
  else
  {
    prefs.remove("apikey");
  }
  prefs.end();
}

bool getSavedRamadanMode()
{
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  bool on = prefs.isKey("ramadan") ? prefs.getBool("ramadan", RAMADAN_MODE_DEFAULT) : RAMADAN_MODE_DEFAULT;
  prefs.end();
  return on;
}

void saveRamadanMode(bool on)
{
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putBool("ramadan", on);
  prefs.end();
}

int getSavedVolume()
{
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  int v = prefs.isKey("volume") ? prefs.getInt("volume", DFPLAYER_VOLUME) : DFPLAYER_VOLUME;
  prefs.end();
  return constrain(v, 0, 30);
}

void saveVolume(int volume)
{
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putInt("volume", constrain(volume, 0, 30));
  prefs.end();
}

int incrementQuickRestartCount()
{
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  int count = (prefs.isKey("qrst") ? prefs.getInt("qrst", 0) : 0) + 1;
  prefs.putInt("qrst", count);
  prefs.end();
  return count;
}

void clearQuickRestartCount()
{
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  if (prefs.isKey("qrst"))
  {
    prefs.remove("qrst");
  }
  prefs.end();
}
