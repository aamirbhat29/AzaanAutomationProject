// CredentialStore - settings saved in the ESP32's flash (NVS). They survive
// restarts and re-flashing.
//
// WiFi networks are one ordered list: the first entry is the most preferred.
// On first boot the list is filled from the built-in networks in secrets.h;
// after that it is managed from the app (secrets.h is only the starting point).
#ifndef CREDENTIAL_STORE_H
#define CREDENTIAL_STORE_H

#include <Arduino.h>

#define MAX_STORED_NETWORKS 5

struct StoredNetwork
{
  String ssid;
  String password;
};

void ensureNetworksSeeded();                                       // call once at boot
int loadStoredNetworks(StoredNetwork out[MAX_STORED_NETWORKS]);    // in preference order; returns count
bool addStoredNetwork(const String &ssid, const String &password); // updates if SSID exists; false if list full
bool removeStoredNetwork(const String &ssid);
bool moveStoredNetwork(const String &ssid, int delta); // -1 = up (more preferred), +1 = down
bool preferStoredNetwork(const String &ssid);          // move to the top

String getAladhanApiKey();                // saved key if set, else secrets.h default
void setAladhanApiKey(const String &key); // empty string = go back to secrets.h default
bool hasCustomAladhanApiKey();

bool getSavedRamadanMode(); // saved value, else RAMADAN_MODE_DEFAULT
void saveRamadanMode(bool on);

uint8_t getSavedPrayerMask(); // bit i set = prayer i (0=Fajr..4=Isha) enabled; default all on
void savePrayerMask(uint8_t mask);

int getSavedVolume(); // 0-30, saved value else DFPLAYER_VOLUME
void saveVolume(int volume);

int incrementQuickRestartCount(); // returns new count
void clearQuickRestartCount();

#endif
