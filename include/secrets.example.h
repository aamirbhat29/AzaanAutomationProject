// secrets.example.h - template for include/secrets.h
//
// Setup: copy this file to include/secrets.h and fill in real values.
//   cp include/secrets.example.h include/secrets.h
// include/secrets.h is gitignored; it is compiled into the firmware when you
// build and flash, so the device gets the values but GitHub never does.
#ifndef SECRETS_H
#define SECRETS_H

struct WiFiCredential
{
  const char *ssid;
  const char *password;
};

// WiFi networks to try; the ESP32 joins whichever is strongest.
static const WiFiCredential WIFI_NETWORKS[] = {
    {"YourHomeWiFi", "your-password"},
    {"YourBackupWiFi", "your-password"},
};

// Aladhan API key (sent as x7xapikey).
static const char ALADHAN_API_KEY[] = "your-aladhan-api-key";

#endif // SECRETS_H
