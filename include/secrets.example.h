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

// Built-in WiFi networks. Networks added later from the "Azaan-Setup" hotspot
// are stored on the device and used as well. Use {"", ""} to have none built in.
static const WiFiCredential WIFI_NETWORKS[] = {
    {"YourHomeWiFi", "your-password"},
    {"YourBackupWiFi", "your-password"},
};

// Password for the "Azaan-Setup" hotspot (8+ characters).
static const char PORTAL_AP_PASSWORD[] = "change-me-123";

// Aladhan API key (sent as x7xapikey). Can also be changed from the hotspot.
static const char ALADHAN_API_KEY[] = "your-aladhan-api-key";

#endif // SECRETS_H
