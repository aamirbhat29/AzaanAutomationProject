// PrayerLogic.h - pure scheduling logic (no Arduino dependencies) so it can be
// unit-tested on a computer: `pio test -e native`.
// Times are minutes since midnight (0..1439).
#ifndef PRAYER_LOGIC_H
#define PRAYER_LOGIC_H

#define NUM_PRAYERS 5 // Fajr, Dhuhr, Asr, Maghrib, Isha

// "HH:MM" -> minutes since midnight, or -1 if malformed.
inline int timeToMinutes(const char *hhmm)
{
  if (hhmm == nullptr)
    return -1;
  for (int i = 0; i < 5; i++)
  {
    if (hhmm[i] == '\0')
      return -1;
  }
  if (hhmm[2] != ':' || hhmm[0] < '0' || hhmm[0] > '9' || hhmm[1] < '0' || hhmm[1] > '9' ||
      hhmm[3] < '0' || hhmm[3] > '9' || hhmm[4] < '0' || hhmm[4] > '9')
    return -1;
  int h = (hhmm[0] - '0') * 10 + (hhmm[1] - '0');
  int m = (hhmm[3] - '0') * 10 + (hhmm[4] - '0');
  if (h > 23 || m > 59)
    return -1;
  return h * 60 + m;
}

// Add (possibly negative) minutes, wrapping around midnight.
inline int addMinutesWrap(int minutes, int delta)
{
  return (((minutes + delta) % 1440) + 1440) % 1440;
}

// Build the "next 5 prayers" rotation for the LCD.
// Today's prayers still ahead (time > now) come first, then tomorrow's prayers
// to make 5 in total. If tomorrow's times are unknown, today's are used as an
// approximation (they differ by a minute or two).
// Writes prayer indices (0=Fajr..4=Isha) to outIdx and whether each is tomorrow's
// to outTomorrow. Always produces NUM_PRAYERS entries.
inline void buildUpcoming(const int today[NUM_PRAYERS], int nowMin,
                          int outIdx[NUM_PRAYERS], bool outTomorrow[NUM_PRAYERS])
{
  int n = 0;
  for (int i = 0; i < NUM_PRAYERS; i++)
  {
    if (today[i] > nowMin)
    {
      outIdx[n] = i;
      outTomorrow[n] = false;
      n++;
    }
  }
  for (int i = 0; n < NUM_PRAYERS; i++)
  {
    outIdx[n] = i;
    outTomorrow[n] = true;
    n++;
  }
}

// Decide which scheduled event (if any) to play now.
// An event is due if it is enabled, not played today, and now is within
// [eventTime, eventTime + catchUpMinutes] (catch-up covers a missed check).
// If several are due (e.g. Iftar and Maghrib Azaan after a delay), the latest
// one wins and the earlier ones are skipped.
// Returns the event index to play, or -1. Sets markPlayed[i] = true for every
// due event (the one played and the ones skipped).
inline int selectEventToPlay(const int eventMin[], const bool enabled[], const bool playedToday[],
                             int count, int nowMin, int catchUpMinutes, bool markPlayed[])
{
  int best = -1;
  for (int i = 0; i < count; i++)
  {
    markPlayed[i] = false;
    if (!enabled[i] || playedToday[i] || eventMin[i] < 0)
      continue;
    int late = nowMin - eventMin[i];
    if (late >= 0 && late <= catchUpMinutes)
    {
      markPlayed[i] = true;
      if (best < 0 || eventMin[i] >= eventMin[best])
        best = i;
    }
  }
  return best;
}

#endif // PRAYER_LOGIC_H
