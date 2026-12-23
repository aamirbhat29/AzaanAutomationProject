// Unit tests for include/PrayerLogic.h. Run on your computer: pio test -e native
#include <unity.h>
#include "../../include/PrayerLogic.h"

void setUp() {}
void tearDown() {}

// ---------- timeToMinutes ----------

void test_time_to_minutes_valid()
{
  TEST_ASSERT_EQUAL(0, timeToMinutes("00:00"));
  TEST_ASSERT_EQUAL(6 * 60 + 2, timeToMinutes("06:02"));
  TEST_ASSERT_EQUAL(23 * 60 + 59, timeToMinutes("23:59"));
  TEST_ASSERT_EQUAL(5 * 60 + 48, timeToMinutes("05:48 (IST)")); // API may append a zone
}

void test_time_to_minutes_invalid()
{
  TEST_ASSERT_EQUAL(-1, timeToMinutes(nullptr));
  TEST_ASSERT_EQUAL(-1, timeToMinutes(""));
  TEST_ASSERT_EQUAL(-1, timeToMinutes("6:02"));
  TEST_ASSERT_EQUAL(-1, timeToMinutes("24:00"));
  TEST_ASSERT_EQUAL(-1, timeToMinutes("12:60"));
  TEST_ASSERT_EQUAL(-1, timeToMinutes("ab:cd"));
  TEST_ASSERT_EQUAL(-1, timeToMinutes("null"));
}

// ---------- addMinutesWrap ----------

void test_add_minutes_wrap()
{
  TEST_ASSERT_EQUAL(5 * 60 + 12, addMinutesWrap(6 * 60 + 2, -50)); // Suhoor 50 min before 06:02
  TEST_ASSERT_EQUAL(17 * 60 + 25, addMinutesWrap(17 * 60 + 24, 1));
  TEST_ASSERT_EQUAL(23 * 60 + 40, addMinutesWrap(30, -50)); // wraps back past midnight
  TEST_ASSERT_EQUAL(10, addMinutesWrap(23 * 60 + 50, 20));  // wraps forward past midnight
}

// ---------- buildUpcoming ----------

static const int TODAY[NUM_PRAYERS] = {6 * 60 + 2, 12 * 60 + 28, 15 * 60 + 46, 17 * 60 + 24, 18 * 60 + 53};

static void assertUpcoming(int nowMin, const int expIdx[], const bool expTomorrow[])
{
  int idx[NUM_PRAYERS];
  bool tom[NUM_PRAYERS];
  buildUpcoming(TODAY, nowMin, idx, tom);
  for (int k = 0; k < NUM_PRAYERS; k++)
  {
    TEST_ASSERT_EQUAL_MESSAGE(expIdx[k], idx[k], "prayer index");
    TEST_ASSERT_EQUAL_MESSAGE(expTomorrow[k], tom[k], "tomorrow flag");
  }
}

void test_upcoming_before_fajr()
{
  const int idx[] = {0, 1, 2, 3, 4};
  const bool tom[] = {false, false, false, false, false};
  assertUpcoming(3 * 60, idx, tom);
}

void test_upcoming_after_asr()
{
  const int idx[] = {3, 4, 0, 1, 2}; // Maghrib, Isha today; Fajr, Dhuhr, Asr tomorrow
  const bool tom[] = {false, false, true, true, true};
  assertUpcoming(16 * 60, idx, tom);
}

void test_upcoming_after_isha()
{
  const int idx[] = {0, 1, 2, 3, 4};
  const bool tom[] = {true, true, true, true, true};
  assertUpcoming(23 * 60 + 49, idx, tom);
}

void test_upcoming_at_exact_prayer_minute_moves_on()
{
  const int idx[] = {2, 3, 4, 0, 1}; // at 12:28 Dhuhr has started; next is Asr
  const bool tom[] = {false, false, false, true, true};
  assertUpcoming(12 * 60 + 28, idx, tom);
}

// ---------- selectEventToPlay ----------
// Events: 0 Suhoor, 1 Fajr, 2 Dhuhr, 3 Asr, 4 Iftar, 5 Maghrib Azaan, 6 Isha

static const int EV_COUNT = 7;

static int select(const int ev[], const bool enabled[], const bool played[], int nowMin, bool mark[])
{
  return selectEventToPlay(ev, enabled, played, EV_COUNT, nowMin, 2, mark);
}

static const int RAMADAN_EVENTS[EV_COUNT] = {5 * 60 + 12, 6 * 60 + 2, 12 * 60 + 28, 15 * 60 + 46,
                                             17 * 60 + 24, 17 * 60 + 25, 18 * 60 + 53};
static const bool ALL_ON[EV_COUNT] = {true, true, true, true, true, true, true};
static const bool NONE_PLAYED[EV_COUNT] = {false, false, false, false, false, false, false};

void test_plays_on_exact_minute()
{
  bool mark[EV_COUNT];
  TEST_ASSERT_EQUAL(2, select(RAMADAN_EVENTS, ALL_ON, NONE_PLAYED, 12 * 60 + 28, mark));
  TEST_ASSERT_TRUE(mark[2]);
}

void test_nothing_between_prayers()
{
  bool mark[EV_COUNT];
  TEST_ASSERT_EQUAL(-1, select(RAMADAN_EVENTS, ALL_ON, NONE_PLAYED, 13 * 60, mark));
}

void test_catch_up_within_window()
{
  bool mark[EV_COUNT];
  TEST_ASSERT_EQUAL(1, select(RAMADAN_EVENTS, ALL_ON, NONE_PLAYED, 6 * 60 + 4, mark)); // 2 min late
}

void test_no_catch_up_after_window()
{
  bool mark[EV_COUNT];
  TEST_ASSERT_EQUAL(-1, select(RAMADAN_EVENTS, ALL_ON, NONE_PLAYED, 6 * 60 + 5, mark)); // 3 min late
}

void test_not_replayed_same_day()
{
  bool mark[EV_COUNT];
  bool played[EV_COUNT] = {false, false, true, false, false, false, false};
  TEST_ASSERT_EQUAL(-1, select(RAMADAN_EVENTS, ALL_ON, played, 12 * 60 + 29, mark));
}

void test_iftar_then_maghrib_azaan_next_minute()
{
  bool mark[EV_COUNT];
  TEST_ASSERT_EQUAL(4, select(RAMADAN_EVENTS, ALL_ON, NONE_PLAYED, 17 * 60 + 24, mark)); // Iftar
  bool played[EV_COUNT] = {false, false, false, false, true, false, false};
  TEST_ASSERT_EQUAL(5, select(RAMADAN_EVENTS, ALL_ON, played, 17 * 60 + 25, mark)); // Azaan
}

void test_missed_iftar_plays_only_azaan()
{
  bool mark[EV_COUNT];
  TEST_ASSERT_EQUAL(5, select(RAMADAN_EVENTS, ALL_ON, NONE_PLAYED, 17 * 60 + 26, mark));
  TEST_ASSERT_TRUE(mark[4]); // Iftar marked as handled so it doesn't play afterwards
  TEST_ASSERT_TRUE(mark[5]);
}

void test_ramadan_off_skips_suhoor_and_iftar()
{
  // Ramadan off: Suhoor and Iftar disabled, Maghrib Azaan at Maghrib time itself
  const int ev[EV_COUNT] = {5 * 60 + 12, 6 * 60 + 2, 12 * 60 + 28, 15 * 60 + 46, 17 * 60 + 24, 17 * 60 + 24, 18 * 60 + 53};
  const bool enabled[EV_COUNT] = {false, true, true, true, false, true, true};
  bool mark[EV_COUNT];
  TEST_ASSERT_EQUAL(-1, select(ev, enabled, NONE_PLAYED, 5 * 60 + 12, mark));
  TEST_ASSERT_EQUAL(5, select(ev, enabled, NONE_PLAYED, 17 * 60 + 24, mark));
  TEST_ASSERT_FALSE(mark[4]);
}

void test_invalid_event_time_ignored()
{
  const int ev[EV_COUNT] = {-1, -1, -1, -1, -1, -1, -1};
  bool mark[EV_COUNT];
  TEST_ASSERT_EQUAL(-1, select(ev, ALL_ON, NONE_PLAYED, 0, mark));
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_time_to_minutes_valid);
  RUN_TEST(test_time_to_minutes_invalid);
  RUN_TEST(test_add_minutes_wrap);
  RUN_TEST(test_upcoming_before_fajr);
  RUN_TEST(test_upcoming_after_asr);
  RUN_TEST(test_upcoming_after_isha);
  RUN_TEST(test_upcoming_at_exact_prayer_minute_moves_on);
  RUN_TEST(test_plays_on_exact_minute);
  RUN_TEST(test_nothing_between_prayers);
  RUN_TEST(test_catch_up_within_window);
  RUN_TEST(test_no_catch_up_after_window);
  RUN_TEST(test_not_replayed_same_day);
  RUN_TEST(test_iftar_then_maghrib_azaan_next_minute);
  RUN_TEST(test_missed_iftar_plays_only_azaan);
  RUN_TEST(test_ramadan_off_skips_suhoor_and_iftar);
  RUN_TEST(test_invalid_event_time_ignored);
  return UNITY_END();
}
