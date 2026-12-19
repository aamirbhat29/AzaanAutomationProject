#ifndef LEDMANAGER_H
#define LEDMANAGER_H

#include <Arduino.h>

// Pin assignments for each LED
extern const int wifiPin;
extern const int dfPlayerPin;
extern const int dhtPin;
extern const int rtcPin;
extern const int esp32Pin;

// Initialize the LED pins
void beginLEDManager();

// Control LED behavior for Wi-Fi status
void setWiFiStatus(bool connected);

// for exposing the Wifi Led functionality
void handleWifiLEDState();

// Control blinking LED for connecting status
void blinkLED(int pin, int interval);

#endif
