#include <unity.h>
#include "core/play.h"

using namespace play;

void setUp(void) {}
void tearDown(void) {}

void test_resting_finger_gives_no_beat(void) {
  TravelMeter m; m.begin(100, 100, 0);
  for (int i = 1; i <= 500; i++) m.sample(100 + (i & 1), 100 + ((i >> 1) & 1), i * 10);   // 1 px jitter, 5 s
  TEST_ASSERT_EQUAL(0, m.beats());
  TEST_ASSERT_EQUAL(0, m.travel());
}

void test_glitch_is_capped(void) {
  TravelMeter m; m.begin(0, 100, 0);
  m.sample(150, 100, 10);
  TEST_ASSERT_EQUAL(24, m.travel());
}

void test_rub_beats_are_paced(void) {
  TravelMeter m; m.begin(0, 100, 0);
  int beats = 0;
  for (int i = 1; i <= 40; i++) beats += m.sample((i & 1) ? 20 : 0, 100, i * 10) ? 1 : 0;   // 20 px per 10 ms, 400 ms
  TEST_ASSERT_TRUE(beats >= 1 && beats <= 2);          // 800 px of travel, but 300 ms pacing
}

void test_tap_classified(void) {
  TravelMeter m; m.begin(50, 50, 1000);
  m.sample(52, 51, 1100);
  TEST_ASSERT_TRUE(m.end(1300));
  TEST_ASSERT_FALSE(m.end(1500));                       // too long
  TravelMeter r; r.begin(50, 50, 1000);
  r.sample(70, 50, 1050);
  TEST_ASSERT_FALSE(r.end(1100));                       // moved
}

void test_bridge_and_progress(void) {
  TEST_ASSERT_TRUE(bridges(1000, 50, 50, 1100, 60, 50));
  TEST_ASSERT_FALSE(bridges(1000, 50, 50, 1200, 55, 50));
  TEST_ASSERT_FALSE(bridges(1000, 50, 50, 1100, 100, 50));
  TravelMeter m; m.begin(0, 0, 0);
  for (int i = 1; i <= 10; i++) m.sample(i * 20, 0, i * 10);   // 200 px
  TEST_ASSERT_EQUAL(40, m.progress(500));
}

void test_tricks_by_points(void) {
  TEST_ASSERT_EQUAL(0, tricksForPoints(2));
  TEST_ASSERT_EQUAL(TRICK_FLIP, tricksForPoints(3));
  TEST_ASSERT_EQUAL(TRICK_FLIP | TRICK_DANCE, tricksForPoints(7));
  TEST_ASSERT_EQUAL(TRICK_FLIP, newTricks(2, 3));
  TEST_ASSERT_EQUAL(0, newTricks(3, 4));
  TEST_ASSERT_EQUAL(TRICK_DANCE, newTricks(6, 7));
}

void test_best_and_catch_zone(void) {
  uint8_t best = 0;
  TEST_ASSERT_FALSE(updateBest(best, 0));
  TEST_ASSERT_TRUE(updateBest(best, 5));
  TEST_ASSERT_FALSE(updateBest(best, 4));
  TEST_ASSERT_EQUAL(5, best);
  TEST_ASSERT_TRUE(updateBest(best, 6));
  TEST_ASSERT_TRUE(catchHit(20, 0, 256));
  TEST_ASSERT_FALSE(catchHit(23, 0, 256));
  TEST_ASSERT_FALSE(catchHit(0, 30, 256));
  TEST_ASSERT_TRUE(catchHit(30, 0, 384));               // scaled 1.5x
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_resting_finger_gives_no_beat);
  RUN_TEST(test_glitch_is_capped);
  RUN_TEST(test_rub_beats_are_paced);
  RUN_TEST(test_tap_classified);
  RUN_TEST(test_bridge_and_progress);
  RUN_TEST(test_tricks_by_points);
  RUN_TEST(test_best_and_catch_zone);
  return UNITY_END();
}
