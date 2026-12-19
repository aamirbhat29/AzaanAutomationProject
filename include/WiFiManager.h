#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>

bool setupWiFi();              // blocking first connect at boot; true if connected
void maintainWiFiConnection(); // call from loop(): non-blocking reconnect by preference order
void requestWiFiReconnect();   // reconnect now using the (possibly changed) preference order
String wifiStateText();        // short status for the app, e.g. "connected", "connecting JIO-Aamir"

#endif
