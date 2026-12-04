#include <unity.h>
#include <string.h>
#include "core/play.h"
#include "play/tricks.h"

using namespace play;

void setUp(void) {}
void tearDown(void) {}

void test_trick_tables(void) {
  const Trick all[2] = {Trick::Flip, Trick::Dance};
  for (Trick t : all) {
    TrickPose p;
    TEST_ASSERT_TRUE(trickPose(t, 0, p));                          // starts at identity
    TEST_ASSERT_EQUAL(0, p.dx + p.dy + p.angle10);
    TEST_ASSERT_EQUAL(256, p.sx256); TEST_ASSERT_EQUAL(256, p.sy256);
    bool moved = false;
    for (uint32_t ms = 0; ms < trickDurationMs(t); ms += 10) {
      TEST_ASSERT_TRUE(trickPose(t, ms, p));
      TEST_ASSERT_TRUE(p.sx256 > 0 && p.sy256 > 0);
      moved |= p.dx || p.dy || p.sx256 != 256;
    }
    TEST_ASSERT_TRUE(moved);
    TEST_ASSERT_FALSE(trickPose(t, trickDurationMs(t), p));       // over: identity
    TEST_ASSERT_EQUAL(0, p.dx + p.dy + p.angle10);
    TEST_ASSERT_EQUAL(256, p.sx256);
  }
  TrickPose p;                                                     // the flip turns once, a whole circle
  trickPose(Trick::Flip, 990, p);
  if (FLIP_ROTATES) TEST_ASSERT_TRUE(p.angle10 > 3300);
}

void test_pick_trick(void) {
  Trick t;
  TEST_ASSERT_FALSE(pickTrick(0, 1234, t));
  TEST_ASSERT_TRUE(pickTrick(TRICK_FLIP, 99999, t));
  TEST_ASSERT_TRUE(t == Trick::Flip);
  bool flip = false, dance = false;
  for (uint32_t r = 0; r < 4096; r += 256) { pickTrick(TRICK_FLIP | TRICK_DANCE, r, t); (t == Trick::Flip ? flip : dance) = true; }
  TEST_ASSERT_TRUE(flip && dance);
}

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

void test_catch_scoring_and_steering(void) {
  TEST_ASSERT_EQUAL(1, catchScore(false));
  TEST_ASSERT_EQUAL(2, catchScore(true));
  for (uint32_t r = 0; r < 5000; r += 7) {
    TEST_ASSERT_TRUE(catchSpawnDelay(r) >= 550 && catchSpawnDelay(r) <= 850);
    TEST_ASSERT_TRUE(catchFallSpeed(r) >= 60 && catchFallSpeed(r) <= 110);
  }
  TEST_ASSERT_EQUAL(112, steerStep(100, 300, 30, 400));   // 12 px in 30 ms
  TEST_ASSERT_EQUAL(103, steerStep(100, 103, 30, 400));   // never overshoots
  TEST_ASSERT_EQUAL(88, steerStep(100, 0, 30, 400));
  TEST_ASSERT_EQUAL(140, steerStep(100, 300, 5000, 400)); // dt capped at 100 ms
}

void test_shuffle_is_a_permutation(void) {
  uint8_t a[12] = {0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5};
  shuffle(a, 12, 12345);
  int cnt[6] = {};
  for (int i = 0; i < 12; i++) cnt[a[i]]++;
  for (int i = 0; i < 6; i++) TEST_ASSERT_EQUAL(2, cnt[i]);
  uint8_t b[12] = {0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5};
  shuffle(b, 12, 999);
  TEST_ASSERT_TRUE(memcmp(a, b, 12) != 0);                // different seeds, different boards
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_resting_finger_gives_no_beat);
  RUN_TEST(test_glitch_is_capped);
  RUN_TEST(test_rub_beats_are_paced);
  RUN_TEST(test_tap_classified);
  RUN_TEST(test_bridge_and_progress);
  RUN_TEST(test_tricks_by_points);
  RUN_TEST(test_trick_tables);
  RUN_TEST(test_pick_trick);
  RUN_TEST(test_best_and_catch_zone);
  RUN_TEST(test_catch_scoring_and_steering);
  RUN_TEST(test_shuffle_is_a_permutation);
  return UNITY_END();
}
