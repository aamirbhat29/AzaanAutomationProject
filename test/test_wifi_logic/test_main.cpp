// Unit tests for include/WifiLogic.h. Run on your computer: pio test -e native
#include <unity.h>
#include "../../include/WifiLogic.h"

void setUp() {}
void tearDown() {}

static const int MIN_GOOD = -80;

void test_preferred_first_even_if_weaker()
{
  // JIO (preferred) -69, Airtel -66: preference wins over raw strength
  int rssi[] = {-69, -66};
  int out[2];
  TEST_ASSERT_EQUAL(2, orderWifiCandidates(rssi, 2, MIN_GOOD, out));
  TEST_ASSERT_EQUAL(0, out[0]);
  TEST_ASSERT_EQUAL(1, out[1]);
}

void test_very_weak_preferred_goes_last()
{
  int rssi[] = {-88, -60, -75};
  int out[3];
  TEST_ASSERT_EQUAL(3, orderWifiCandidates(rssi, 3, MIN_GOOD, out));
  TEST_ASSERT_EQUAL(1, out[0]);
  TEST_ASSERT_EQUAL(2, out[1]);
  TEST_ASSERT_EQUAL(0, out[2]); // still tried, as a last resort
}

void test_not_visible_skipped()
{
  int rssi[] = {WIFI_NOT_VISIBLE, -70, WIFI_NOT_VISIBLE};
  int out[3];
  TEST_ASSERT_EQUAL(1, orderWifiCandidates(rssi, 3, MIN_GOOD, out));
  TEST_ASSERT_EQUAL(1, out[0]);
}

void test_none_visible()
{
  int rssi[] = {WIFI_NOT_VISIBLE, WIFI_NOT_VISIBLE};
  int out[2];
  TEST_ASSERT_EQUAL(0, orderWifiCandidates(rssi, 2, MIN_GOOD, out));
}

void test_empty_list()
{
  int out[1];
  TEST_ASSERT_EQUAL(0, orderWifiCandidates(nullptr, 0, MIN_GOOD, out));
}

void test_threshold_is_inclusive()
{
  int rssi[] = {-80, -50};
  int out[2];
  orderWifiCandidates(rssi, 2, MIN_GOOD, out);
  TEST_ASSERT_EQUAL(0, out[0]); // exactly -80 counts as usable
}

int main(int, char **)
{
  UNITY_BEGIN();
  RUN_TEST(test_preferred_first_even_if_weaker);
  RUN_TEST(test_very_weak_preferred_goes_last);
  RUN_TEST(test_not_visible_skipped);
  RUN_TEST(test_none_visible);
  RUN_TEST(test_empty_list);
  RUN_TEST(test_threshold_is_inclusive);
  return UNITY_END();
}
