// Api - JSON command API shared by the WiFi (HTTP POST /api) and Bluetooth transports.
//
// Request:  {"cmd": "<name>", "id": <optional number>, ...arguments}
// Response: {"ok": true, ...} or {"ok": false, "error": "<message>"}; "id" is echoed back
//
// Commands:
//   status                         device, WiFi, sensor, prayer times, settings
//   prayers.set     {index, on}    per-prayer Azaan on/off (0=Fajr..4=Isha)
//   ramadan.set     {on}
//   volume.set      {level}        0-30
//   audio.play      {track}        1-7 (see config.h TRACK_*)
//   audio.stop
//   networks.list                  saved networks in preference order
//   networks.scan                  visible 2.4 GHz networks
//   networks.add    {ssid, password}
//   networks.remove {ssid}
//   networks.prefer {ssid}         move to top and reconnect if needed
//   networks.move   {ssid, delta}  -1 = up, +1 = down
//   apikey.set      {key}          "" = built-in key
//   system.restart
#ifndef API_H
#define API_H

#include <Arduino.h>

String handleApiRequest(const String &requestJson);
void handleApiDeferred(); // call from loop(): performs actions that must happen after replying (restart)

#endif
