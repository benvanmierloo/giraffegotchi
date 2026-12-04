#include <unity.h>
#include "core/power.h"
#include "care_config.h"

using power::Stage;

void setUp(void) {}
void tearDown(void) {}

static const uint32_t T_DOZE = DOZE_AFTER_MS;
static const uint32_t T_DIM  = DOZE_AFTER_MS + DIM_AFTER_DOZE_MS;
static const uint32_t T_DARK = DOZE_AFTER_MS + DIM_AFTER_DOZE_MS + DARK_AFTER_DIM_MS;

static power::Result step(power::Idle& i, uint32_t t, bool busy = false, bool shown = true, bool noSleep = false) {
  return i.update(t, busy, shown, noSleep);
}

void test_full_chain_timings(void) {
  power::Idle i(1000);
  TEST_ASSERT_EQUAL(Stage::Awake,  step(i, 1000 + T_DOZE - 1).stage);
  power::Result r = step(i, 1000 + T_DOZE);
  TEST_ASSERT_EQUAL(Stage::Dozing, r.stage);
  TEST_ASSERT_TRUE(r.changed);
  TEST_ASSERT_FALSE(step(i, 1000 + T_DOZE + 5).changed);       // edge reported once
  TEST_ASSERT_EQUAL(Stage::Dozing, step(i, 1000 + T_DIM - 1).stage);
  TEST_ASSERT_EQUAL(Stage::Dimmed, step(i, 1000 + T_DIM).stage);
  TEST_ASSERT_EQUAL(Stage::Dimmed, step(i, 1000 + T_DARK - 1).stage);
  r = step(i, 1000 + T_DARK);
  TEST_ASSERT_EQUAL(Stage::Dark, r.stage);
  TEST_ASSERT_TRUE(r.changed);
}

void test_busy_holds_and_counts_from_its_end(void) {
  power::Idle i(0);
  for (uint32_t t = 0; t <= 5 * 60000; t += 1000)              // 5 min busy: never leaves Awake
    TEST_ASSERT_EQUAL(Stage::Awake, step(i, t, true).stage);
  const uint32_t end = 5 * 60000;
  TEST_ASSERT_EQUAL(Stage::Awake,  step(i, end + T_DOZE - 1).stage);
  TEST_ASSERT_EQUAL(Stage::Dozing, step(i, end + T_DOZE).stage);
  // busy while Dozing pulls it back to Awake
  TEST_ASSERT_EQUAL(Stage::Awake,  step(i, end + T_DOZE + 10, true).stage);
}

void test_away_skips_doze(void) {
  power::Idle i(0);
  TEST_ASSERT_EQUAL(Stage::Awake, step(i, T_DOZE, false, false).stage);   // no doze
  TEST_ASSERT_EQUAL(Stage::Awake, step(i, T_DIM - 1, false, false).stage);
  TEST_ASSERT_EQUAL(Stage::Dimmed, step(i, T_DIM, false, false).stage);
  TEST_ASSERT_EQUAL(Stage::Dark,   step(i, T_DARK, false, false).stage);
}

void test_lights_out_goes_dark_after_a_minute(void) {
  power::Idle i(0);
  step(i, 1000);
  i.lightsOut(2000);
  power::Result r = step(i, 2001);
  TEST_ASSERT_EQUAL(Stage::Dimmed, r.stage);
  TEST_ASSERT_TRUE(r.changed);
  TEST_ASSERT_EQUAL(Stage::Dimmed, step(i, 2000 + LIGHTS_OUT_DARK_MS - 1).stage);
  TEST_ASSERT_EQUAL(Stage::Dark,   step(i, 2000 + LIGHTS_OUT_DARK_MS).stage);
  // lights-out from Dozing also goes to Dimmed
  power::Idle j(0);
  step(j, T_DOZE);
  j.lightsOut(T_DOZE + 10);
  TEST_ASSERT_EQUAL(Stage::Dimmed, step(j, T_DOZE + 11).stage);
}

void test_no_sleep_caps_at_dimmed(void) {
  power::Idle i(0);
  TEST_ASSERT_EQUAL(Stage::Dimmed, step(i, 10 * 60000, false, true, true).stage);
  TEST_ASSERT_EQUAL(Stage::Dimmed, step(i, 60 * 60000, false, true, true).stage);
  i.lightsOut(60 * 60000);
  TEST_ASSERT_EQUAL(Stage::Dimmed, step(i, 70 * 60000, false, true, true).stage);
}

void test_lit_wake_from_dark_restarts_chain(void) {
  power::Idle i(0);
  step(i, T_DARK);
  const uint32_t wake = T_DARK + 8 * 3600000u;                 // 07:00 edge, hours later
  i.litWake(wake);
  power::Result r = step(i, wake);
  TEST_ASSERT_EQUAL(Stage::Awake, r.stage);
  TEST_ASSERT_TRUE(r.changed);
  TEST_ASSERT_EQUAL(Stage::Awake,  step(i, wake + T_DOZE - 1).stage);   // no instant Dark
  TEST_ASSERT_EQUAL(Stage::Dozing, step(i, wake + T_DOZE).stage);
}

void test_touch_from_every_stage_returns_to_awake(void) {
  const uint32_t at[4]    = {10, T_DOZE, T_DIM, T_DARK};
  const Stage    expect[4] = {Stage::Awake, Stage::Dozing, Stage::Dimmed, Stage::Dark};
  for (int k = 0; k < 4; k++) {
    power::Idle i(0);
    TEST_ASSERT_EQUAL(expect[k], step(i, at[k]).stage);
    i.activity(at[k] + 5);
    power::Result r = step(i, at[k] + 5);
    TEST_ASSERT_EQUAL(Stage::Awake, r.stage);
    TEST_ASSERT_EQUAL(k != 0, r.changed);
    TEST_ASSERT_EQUAL(Stage::Awake, step(i, at[k] + 5 + T_DOZE - 1).stage);   // chain restarted
  }
  // activity also cancels lights-out
  power::Idle j(0);
  j.lightsOut(100);
  step(j, 101);
  j.activity(200);
  TEST_ASSERT_EQUAL(Stage::Awake, step(j, 200 + LIGHTS_OUT_DARK_MS + 5).stage);
}

void test_skip_steps_through_stages(void) {
  power::Idle i(0);
  step(i, 100);
  TEST_ASSERT_EQUAL(Stage::Dozing, i.skip(100).stage);
  TEST_ASSERT_EQUAL(Stage::Dozing, step(i, 101).stage);         // holds, no snap back
  TEST_ASSERT_EQUAL(Stage::Dimmed, i.skip(200).stage);
  power::Result r = i.skip(300);
  TEST_ASSERT_EQUAL(Stage::Dark, r.stage);
  TEST_ASSERT_TRUE(r.changed);
  r = i.skip(400);
  TEST_ASSERT_EQUAL(Stage::Dark, r.stage);
  TEST_ASSERT_FALSE(r.changed);
  // away skips Dozing; no-sleep stops at Dimmed
  power::Idle j(0);
  step(j, 10, false, false);
  TEST_ASSERT_EQUAL(Stage::Dimmed, j.skip(10).stage);
  power::Idle k(0);
  step(k, 10, false, true, true);
  k.skip(10); k.skip(11);
  TEST_ASSERT_EQUAL(Stage::Dimmed, k.skip(12).stage);
}

void test_start_dark_stays_dark_until_a_lit_wake(void) {
  power::Idle i(0);
  i.startDark(1000);
  power::Result r = step(i, 1001);
  TEST_ASSERT_EQUAL(Stage::Dark, r.stage);
  TEST_ASSERT_FALSE(r.changed);                                   // no edge: it booted dark
  TEST_ASSERT_EQUAL(Stage::Dark, step(i, 1000 + 10 * T_DARK).stage);
  i.litWake(5000);
  TEST_ASSERT_EQUAL(Stage::Awake, step(i, 5001).stage);           // lit: the chain starts over
  TEST_ASSERT_EQUAL(Stage::Dozing, step(i, 5000 + T_DOZE).stage);
}

void test_millis_wrap(void) {
  const uint32_t start = 0xFFFFFFFFu - 1000;
  power::Idle i(start);
  TEST_ASSERT_EQUAL(Stage::Awake,  step(i, start + 1000).stage);
  TEST_ASSERT_EQUAL(Stage::Dozing, step(i, start + T_DOZE).stage);   // wraps past 0
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_full_chain_timings);
  RUN_TEST(test_busy_holds_and_counts_from_its_end);
  RUN_TEST(test_away_skips_doze);
  RUN_TEST(test_lights_out_goes_dark_after_a_minute);
  RUN_TEST(test_no_sleep_caps_at_dimmed);
  RUN_TEST(test_lit_wake_from_dark_restarts_chain);
  RUN_TEST(test_touch_from_every_stage_returns_to_awake);
  RUN_TEST(test_skip_steps_through_stages);
  RUN_TEST(test_start_dark_stays_dark_until_a_lit_wake);
  RUN_TEST(test_millis_wrap);
  return UNITY_END();
}
