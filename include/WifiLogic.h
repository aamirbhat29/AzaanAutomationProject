// WifiLogic.h - pure WiFi network selection (no Arduino dependencies, unit-tested).
#ifndef WIFI_LOGIC_H
#define WIFI_LOGIC_H

#define WIFI_NOT_VISIBLE (-1000)

// Decide the order in which to try saved networks.
// rssi[i] = signal (dBm) of saved network i, which is listed in preference order,
// or WIFI_NOT_VISIBLE if it was not seen in the scan.
// Networks with a usable signal (>= minGoodRssi) are tried first, in preference
// order; weak-but-visible ones follow as a last resort. Not-visible ones are skipped.
// Writes saved-network indices to out[]; returns how many.
inline int orderWifiCandidates(const int rssi[], int count, int minGoodRssi, int out[])
{
  int n = 0;
  for (int i = 0; i < count; i++)
  {
    if (rssi[i] != WIFI_NOT_VISIBLE && rssi[i] >= minGoodRssi)
      out[n++] = i;
  }
  for (int i = 0; i < count; i++)
  {
    if (rssi[i] != WIFI_NOT_VISIBLE && rssi[i] < minGoodRssi)
      out[n++] = i;
  }
  return n;
}

#endif // WIFI_LOGIC_H
