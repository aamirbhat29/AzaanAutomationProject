// BleManager - Bluetooth Low Energy access to the same JSON API as WiFi (see Api.h).
//
// GATT service BLE_SERVICE_UUID with one characteristic BLE_RPC_UUID:
//   - the app writes a JSON request followed by "\n" (may be split over several writes)
//   - the device replies with notifications carrying the JSON response, ending with "\n"
// Pairing with the PIN BLE_PASSKEY (secrets.h) is required before requests are accepted.
#ifndef BLE_MANAGER_H
#define BLE_MANAGER_H

#include <stdint.h>

#define BLE_SERVICE_UUID "fc35a1e8-5e8d-454d-a026-2584abc63651"
#define BLE_RPC_UUID "0b4e1ae1-831e-436b-8f46-4c8d26120a67"

void setupBle();
void handleBle(); // call from loop(): runs pending requests and sends replies
bool isBleConnected();
bool isBlePairing();  // true while a new phone/computer is pairing (PIN shown on the LCD)
uint32_t getBlePin();

#endif
