// ConfigPortal - "Azaan-Setup" WiFi hotspot with a setup page for changing
// WiFi networks and the API key from a phone. Runs alongside normal operation
// (prayers keep playing) and closes itself after CONFIG_PORTAL_TIMEOUT_MS.
#ifndef CONFIG_PORTAL_H
#define CONFIG_PORTAL_H

void startConfigPortal();
void handleConfigPortal(); // call from loop(): serves the page, watches the BOOT button, handles timeout
bool isConfigPortalActive();

#endif
