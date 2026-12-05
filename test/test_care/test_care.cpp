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

// ---- nextEdgeUtc (power-saving D7) ----

// Local wall time -> UTC seconds (Hinnant's days_from_civil).
static int64_t utcOf(int y, int m, int d, int hh, int mm, int tzMin) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const int64_t days = era * 146097 + (int64_t)doe - 719468;
  return days * 86400 + hh * 3600 + mm * 60 - (int64_t)tzMin * 60;
}

void test_next_edge_weekday_morning(void) {
  const care::Schedule s = care::defaultSchedule();      // school 08:30-15:30 Mon-Fri, night 20:00-07:00
  // Fri 2026-12-04 07:30 -> school start 08:30; then school end; then bedtime.
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 4, 8, 30, 0), care::nextEdgeUtc(s, utcOf(2026, 12, 4, 7, 30, 0), 0));
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 4, 15, 30, 0), care::nextEdgeUtc(s, utcOf(2026, 12, 4, 8, 30, 0), 0));  // strictly after
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 4, 20, 0, 0), care::nextEdgeUtc(s, utcOf(2026, 12, 4, 15, 30, 0), 0));
  // the same moments in CET (+60): the edge is in local time
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 4, 8, 30, 60), care::nextEdgeUtc(s, utcOf(2026, 12, 4, 7, 30, 60), 60));
}

void test_next_edge_friday_evening_to_monday(void) {
  const care::Schedule s = care::defaultSchedule();
  const int64_t expect[] = {
    utcOf(2026, 12, 4, 20, 0, 60),  utcOf(2026, 12, 5, 7, 0, 60),   // Fri bedtime, Sat wake (no school)
    utcOf(2026, 12, 5, 20, 0, 60),  utcOf(2026, 12, 6, 7, 0, 60),   // Sat bedtime, Sun wake
    utcOf(2026, 12, 6, 20, 0, 60),  utcOf(2026, 12, 7, 7, 0, 60),   // Sun bedtime, Mon wake
    utcOf(2026, 12, 7, 8, 30, 60),  utcOf(2026, 12, 7, 15, 30, 60), // Mon school start and end
  };
  int64_t t = utcOf(2026, 12, 4, 15, 30, 60);                       // Fri school just ended
  for (int64_t want : expect) {
    t = care::nextEdgeUtc(s, t, 60);
    TEST_ASSERT_EQUAL_INT64(want, t);
  }
}

void test_next_edge_skips_holiday_range(void) {
  care::Schedule s = care::defaultSchedule();
  s.breaks[0] = {20261207, 20261209};                               // Mon-Wed off
  // Sun 20:30 -> Mon wake 07:00, then NO school start: straight to bedtime Mon 20:00 ...
  int64_t t = care::nextEdgeUtc(s, utcOf(2026, 12, 6, 20, 30, 60), 60);
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 7, 7, 0, 60), t);
  t = care::nextEdgeUtc(s, t, 60);
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 7, 20, 0, 60), t);
  // Wed (still break) -> Wed wake, Wed bedtime, Thu wake, then Thu school start
  t = care::nextEdgeUtc(s, utcOf(2026, 12, 9, 20, 0, 60), 60);
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 10, 7, 0, 60), t);
  t = care::nextEdgeUtc(s, t, 60);
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 10, 8, 30, 60), t);
}

void test_next_edge_night_wraps_midnight(void) {
  const care::Schedule s = care::defaultSchedule();
  // Sat 23:00 (night) -> Sun 07:00; Sun 00:30 -> Sun 07:00 the same day.
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 6, 7, 0, 0), care::nextEdgeUtc(s, utcOf(2026, 12, 5, 23, 0, 0), 0));
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 6, 7, 0, 0), care::nextEdgeUtc(s, utcOf(2026, 12, 6, 0, 30, 0), 0));
  // UTC is still Fri 23:30 but it is Sat 00:30 in CET: the wake edge is Sat 07:00 local
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 5, 7, 0, 60), care::nextEdgeUtc(s, utcOf(2026, 12, 4, 23, 30, 0), 60));
  // no night and no school configured: no edge
  care::Schedule none = s; none.schoolDays = 0; none.wakeMin = none.bedtimeMin;
  TEST_ASSERT_EQUAL_INT64(0, care::nextEdgeUtc(none, utcOf(2026, 12, 4, 12, 0, 0), 0));
}

// ---- timeCheckUtc (power-saving D8) ----

void test_time_check_due_once_a_night(void) {
  const care::Schedule s = care::defaultSchedule();      // night 20:00-07:00
  const int C = 180;                                      // 03:00
  const int64_t at0300 = utcOf(2026, 12, 5, 3, 0, 60);
  // evening (night, before the check) and daytime: the coming 03:00
  TEST_ASSERT_EQUAL_INT64(at0300, care::timeCheckUtc(s, C, utcOf(2026, 12, 4, 21, 0, 60), 60, 0));
  TEST_ASSERT_EQUAL_INT64(at0300, care::timeCheckUtc(s, C, utcOf(2026, 12, 4, 12, 0, 60), 60, 0));
  // 03:00:30 and 06:59: due (postponed while lit, still due until the wake time)
  TEST_ASSERT_EQUAL_INT64(at0300, care::timeCheckUtc(s, C, at0300 + 30, 60, 0));
  TEST_ASSERT_EQUAL_INT64(at0300, care::timeCheckUtc(s, C, utcOf(2026, 12, 5, 6, 59, 60), 60, 0));
  // 07:00: the wake time skips it to the next night
  TEST_ASSERT_EQUAL_INT64(at0300 + 86400, care::timeCheckUtc(s, C, utcOf(2026, 12, 5, 7, 0, 60), 60, 0));
  // done tonight (at 03:00:05): the next night, also when NTP stepped the clock back to 02:58
  TEST_ASSERT_EQUAL_INT64(at0300 + 86400, care::timeCheckUtc(s, C, at0300 + 20, 60, at0300 + 5));
  TEST_ASSERT_EQUAL_INT64(at0300 + 86400, care::timeCheckUtc(s, C, at0300 - 120, 60, at0300 + 5));
  // a check last night does not block tonight's
  TEST_ASSERT_EQUAL_INT64(at0300, care::timeCheckUtc(s, C, at0300 + 30, 60, at0300 - 86400 + 5));
}

void test_time_check_outside_night_or_no_night(void) {
  care::Schedule s = care::defaultSchedule();
  TEST_ASSERT_EQUAL_INT64(0, care::timeCheckUtc(s, 12 * 60, utcOf(2026, 12, 4, 21, 0, 0), 0, 0));   // noon: not in the night
  // a night that does not wrap (01:00-05:00), check at the bedtime minute itself
  s.bedtimeMin = 60; s.wakeMin = 300;
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 5, 1, 0, 0), care::timeCheckUtc(s, 60, utcOf(2026, 12, 4, 23, 0, 0), 0, 0));
  TEST_ASSERT_EQUAL_INT64(utcOf(2026, 12, 5, 1, 0, 0), care::timeCheckUtc(s, 60, utcOf(2026, 12, 5, 4, 0, 0), 0, 0));
  s.wakeMin = s.bedtimeMin;                               // no night configured
  TEST_ASSERT_EQUAL_INT64(0, care::timeCheckUtc(s, 60, utcOf(2026, 12, 5, 1, 30, 0), 0, 0));
}

void test_clock_retry_backoff(void) {
  const uint32_t H = 3600000;
  TEST_ASSERT_EQUAL_UINT32(1 * H, care::clockRetryDelayMs(0));
  TEST_ASSERT_EQUAL_UINT32(2 * H, care::clockRetryDelayMs(1));
  TEST_ASSERT_EQUAL_UINT32(4 * H, care::clockRetryDelayMs(2));
  TEST_ASSERT_EQUAL_UINT32(8 * H, care::clockRetryDelayMs(3));
  TEST_ASSERT_EQUAL_UINT32(8 * H, care::clockRetryDelayMs(4));          // capped: at most three restarts a day
  TEST_ASSERT_EQUAL_UINT32(8 * H, care::clockRetryDelayMs(0xFFFFFFFFu));
  uint32_t prev = 0;                                                    // never 0, never shorter than the one before
  for (uint32_t n = 0; n < 40; n++) {
    const uint32_t d = care::clockRetryDelayMs(n, 60000);              // a developer's 1 min first delay
    TEST_ASSERT_TRUE(d >= prev && d > 0 && d <= care::CLOCK_RETRY_MAX_MS);
    prev = d;
  }
  TEST_ASSERT_EQUAL_UINT32(1, care::clockRetryDelayMs(0, 0));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_school_window_edges);
  RUN_TEST(test_overnight_gap_counts_only_morning);
  RUN_TEST(test_long_gap_caps_and_bad_last_seen_is_zero);
  RUN_TEST(test_next_edge_weekday_morning);
  RUN_TEST(test_next_edge_friday_evening_to_monday);
  RUN_TEST(test_next_edge_skips_holiday_range);
  RUN_TEST(test_next_edge_night_wraps_midnight);
  RUN_TEST(test_time_check_due_once_a_night);
  RUN_TEST(test_time_check_outside_night_or_no_night);
  RUN_TEST(test_clock_retry_backoff);
  return UNITY_END();
}
