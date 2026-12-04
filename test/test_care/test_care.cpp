#include <unity.h>
#include "core/care.h"

void setUp(void) {}
void tearDown(void) {}

static const int64_t FRI_2100_UTC = 1796418000;   // 2026-12-04 21:00 UTC (a Friday)
static const int64_t SAT_0730_UTC = 1796455800;   // 2026-12-05 07:30 UTC

void test_school_window_edges(void) {
  const care::Schedule s = care::defaultSchedule();
  TEST_ASSERT_TRUE(care::inSchool(s, 20261204, 5, 15 * 60 + 29));    // Fri 15:29 in
  TEST_ASSERT_FALSE(care::inSchool(s, 20261204, 5, 15 * 60 + 30));   // Fri 15:30 out (end exclusive)
  TEST_ASSERT_FALSE(care::inSchool(s, 20261205, 6, 10 * 60));        // Sat 10:00 out
  TEST_ASSERT_TRUE(care::inNight(s, 23 * 60));             // night wraps midnight
  TEST_ASSERT_FALSE(care::inNight(s, 12 * 60));
}

void test_overnight_gap_counts_only_morning(void) {
  const care::Schedule s = care::defaultSchedule();
  // 21:00 -> 07:00 is night (0), 07:00 -> 07:30 counts fully.
  TEST_ASSERT_EQUAL_UINT32(30u * 60 * 1000, care::catchUpWorldMs(s, FRI_2100_UTC, SAT_0730_UTC, 0));
}

void test_long_gap_caps_and_bad_last_seen_is_zero(void) {
  const care::Schedule s = care::defaultSchedule();
  TEST_ASSERT_EQUAL_UINT32(care::CATCHUP_CAP_MS,
                           care::catchUpWorldMs(s, FRI_2100_UTC - 2 * 86400, FRI_2100_UTC, 0));
  TEST_ASSERT_EQUAL_UINT32(0, care::catchUpWorldMs(s, SAT_0730_UTC, FRI_2100_UTC, 0));   // future
  TEST_ASSERT_EQUAL_UINT32(0, care::catchUpWorldMs(s, 0, FRI_2100_UTC, 0));              // unknown
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_school_window_edges);
  RUN_TEST(test_overnight_gap_counts_only_morning);
  RUN_TEST(test_long_gap_caps_and_bad_last_seen_is_zero);
  return UNITY_END();
}
