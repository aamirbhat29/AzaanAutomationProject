// CredentialStore - WiFi networks and API key saved in the ESP32's flash (NVS).
// Values saved here (via the setup portal) survive reboots and re-flashing,
// and are used in addition to / instead of the defaults in secrets.h.
#ifndef CREDENTIAL_STORE_H
#define CREDENTIAL_STORE_H

#include <Arduino.h>

#define MAX_STORED_NETWORKS 5

struct StoredNetwork
{
  String ssid;
  String password;
};

int loadStoredNetworks(StoredNetwork out[MAX_STORED_NETWORKS]); // returns count
void addStoredNetwork(const String &ssid, const String &password); // replaces same SSID; drops oldest when full
void removeStoredNetwork(int index);

String getAladhanApiKey();               // saved key if set, else secrets.h default
void setAladhanApiKey(const String &key); // empty string = go back to secrets.h default
bool hasCustomAladhanApiKey();

bool getSavedRamadanMode();       // saved value, else RAMADAN_MODE_DEFAULT
void saveRamadanMode(bool on);

int getSavedVolume();            // 0-30, saved value else DFPLAYER_VOLUME
void saveVolume(int volume);

int incrementQuickRestartCount(); // returns new count
void clearQuickRestartCount();

#endif
