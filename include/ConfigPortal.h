// ConfigPortal - the settings page (WiFi networks, volume, Ramadan mode, API key).
// Reachable two ways:
//  - on the home WiFi at http://azaan.local (login: SETTINGS_USERNAME + hotspot password)
//  - via the "Azaan-Setup" hotspot, which opens automatically when WiFi fails at boot,
//    after QUICK_RESTARTS_FOR_HOTSPOT quick restarts, or by holding BOOT for 3 s.
// Prayers keep playing while it is open; the hotspot closes after CONFIG_PORTAL_TIMEOUT_MS idle.
#ifndef CONFIG_PORTAL_H
#define CONFIG_PORTAL_H

// Call first thing in setup(). Returns this boot's quick-restart count; when it
// reaches QUICK_RESTARTS_FOR_HOTSPOT the caller should open the hotspot.
int registerBootForQuickRestart();

void startSettingsServer(); // settings page on the home network (call after WiFi setup)
void startConfigPortal();   // open the "Azaan-Setup" hotspot (also starts the settings server)
void handleConfigPortal();  // call from loop()
bool isConfigPortalActive();

#endif
