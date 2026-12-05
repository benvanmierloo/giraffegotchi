#include <unity.h>
#include "pet.h"

// hatch-and-grow D13: the stage rate shortens the decay/poop intervals (x1.5 baby, x1.25 kid)
static void test_stage_rate_speeds_decay() {
  Pet a, b, c;
  b.setStageRateQ8(384);   // baby
  c.setStageRateQ8(320);   // kid
  const uint32_t span = 3 * Pet::DECAY_INTERVAL_MS * 4;   // 12 grown-up decay steps
  a.update(span); b.update(span); c.update(span);
  TEST_ASSERT_EQUAL_UINT8(100 - 12, a.hunger());
  TEST_ASSERT_EQUAL_UINT8(100 - 18, b.hunger());   // x1.5
  TEST_ASSERT_EQUAL_UINT8(100 - 15, c.hunger());   // x1.25
  // the catch-up uses the same intervals
  Pet d; d.setStageRateQ8(384);
  d.catchUp(span);
  TEST_ASSERT_EQUAL_UINT8(100 - 18, d.hunger());
}

// The rate touches the needs only: the sick onset still counts plain world time.
static void test_stage_rate_leaves_sick_timer() {
  Pet p; p.setStageRateQ8(384);
  p.load(0, 100, 100, 100, 0);
  p.update(Pet::SICK_MS - 1000);
  TEST_ASSERT_FALSE(p.sick());
  p.update(1000);
  TEST_ASSERT_TRUE(p.sick());
}

// A stage nap pauses the world like night sleep, shows Sleepy, and a care action ends it.
static void test_stage_nap_pauses_and_wakes() {
  Pet p;
  p.update(Pet::EXCITED_MS);                         // settle past the Excited window
  p.setStageNap(true);
  TEST_ASSERT_TRUE(p.nightSleeping());
  TEST_ASSERT_FALSE(p.napping());                    // not the clock-unknown nap
  TEST_ASSERT_EQUAL(Emotion::Sleepy, p.emotion());
  p.update(Pet::DECAY_INTERVAL_MS * 5);
  TEST_ASSERT_EQUAL_UINT8(100, p.hunger());          // meters hold
  p.meal();
  TEST_ASSERT_FALSE(p.stageNapping());
  TEST_ASSERT_FALSE(p.nightSleeping());
}

// power-saving D7: a dark gap is replayed in <= 60 s steps instead of 1 s steps. With hunger
// hitting 0 mid-gap, everything matches EXACTLY except one known quantisation: the sick-onset
// timer adds the whole step in which Hunger reached 0 (update() decays first, then counts the
// step as "empty"), so a 60 s step starts the onset up to 60 s EARLY (never late). The test
// pins that bound.
static int absDiff(int a, int b) { return a > b ? a - b : b - a; }

static void test_stepped_gap_matches_one_second_steps() {
  const uint32_t gap = 6u * 3600 * 1000;
  Pet fine, coarse;
  fine.load(20, 100, 100, 100, 0);       // hunger empties after ~96 min; sick 2 h later (~3 h 36 min)
  coarse.load(20, 100, 100, 100, 0);
  fine.update(Pet::EXCITED_MS);          // settle past the Excited window, as main's pet has
  coarse.update(Pet::EXCITED_MS);
  uint32_t sickFine = 0, sickCoarse = 0;
  for (uint32_t t = 0; t < gap; t += 1000)  { fine.update(1000);   if (!sickFine && fine.sick())     sickFine = t + 1000; }
  for (uint32_t t = 0; t < gap; t += 60000) { coarse.update(60000); if (!sickCoarse && coarse.sick()) sickCoarse = t + 60000; }
  TEST_ASSERT_TRUE(sickFine && sickCoarse);
  TEST_ASSERT_TRUE(sickCoarse <= sickFine);                  // never late
  TEST_ASSERT_TRUE(sickFine - sickCoarse < 60000);           // early by less than one step

  const CareState x = fine.state(), y = coarse.state();
  TEST_ASSERT_EQUAL_UINT8(x.hunger, y.hunger);   TEST_ASSERT_EQUAL_UINT8(0, y.hunger);
  TEST_ASSERT_EQUAL_UINT8(x.thirst, y.thirst);   TEST_ASSERT_EQUAL_UINT8(x.fun, y.fun);
  TEST_ASSERT_EQUAL_UINT8(x.hygiene, y.hygiene);
  TEST_ASSERT_EQUAL_UINT8(x.poop, y.poop);       TEST_ASSERT_EQUAL_UINT8(x.weight, y.weight);
  TEST_ASSERT_EQUAL(x.sick, y.sick);             TEST_ASSERT_TRUE(y.sick);
  TEST_ASSERT_EQUAL(x.away, y.away);
  TEST_ASSERT_EQUAL(int(fine.emotion()), int(coarse.emotion()));
  TEST_ASSERT_TRUE(absDiff(x.sickMin, y.sickMin) <= 1);      // saved minutes: the same early-onset step
}

void setUp(void) {}
void tearDown(void) {}

#define ASSERT_EMOTION(expected, pet) \
  TEST_ASSERT_EQUAL(int(expected), int((pet).emotion()))

// ---- hunger mechanics (unchanged) ----

void test_decay_tick(void) {
  Pet p(80);
  p.update(Pet::DECAY_INTERVAL_MS);
  TEST_ASSERT_EQUAL_UINT8(79, p.hunger());
}

void test_meal(void) {
  Pet p(40);
  p.meal();
  TEST_ASSERT_EQUAL_UINT8(100, p.hunger());
}

void test_meal_clamp(void) {
  Pet p(100);
  p.meal();
  TEST_ASSERT_EQUAL_UINT8(100, p.hunger());
}

void test_meal_partial_clamp(void) {
  Pet p(90);
  p.meal();
  TEST_ASSERT_EQUAL_UINT8(100, p.hunger());
}

void test_decay_clamp_zero(void) {
  Pet p(0);
  p.update(Pet::DECAY_INTERVAL_MS);
  TEST_ASSERT_EQUAL_UINT8(0, p.hunger());
}

// ---- the other three stats decay + replenish the same way ----

void test_thirst_decay_tick(void) {
  Pet p(100, 80);
  p.update(Pet::DECAY_INTERVAL_MS);
  TEST_ASSERT_EQUAL_UINT8(79, p.thirst());
}

void test_fun_decay_tick(void) {
  Pet p(100, 100, 80);
  p.update(Pet::DECAY_INTERVAL_MS);
  TEST_ASSERT_EQUAL_UINT8(79, p.fun());
}

void test_hygiene_not_timed(void) {
  Pet p(100, 100, 100, 80);
  p.update(Pet::DECAY_INTERVAL_MS);   // hygiene is not on the decay timer, only poop
  TEST_ASSERT_EQUAL_UINT8(80, p.hygiene());
}

void test_all_stats_decay_together(void) {
  Pet p(50, 50, 50, 50);
  p.update(Pet::DECAY_INTERVAL_MS);
  TEST_ASSERT_EQUAL_UINT8(49, p.hunger());
  TEST_ASSERT_EQUAL_UINT8(49, p.thirst());
  TEST_ASSERT_EQUAL_UINT8(49, p.fun());
  TEST_ASSERT_EQUAL_UINT8(50, p.hygiene());  // hygiene exempt from timed decay
}

void test_drink(void) {
  Pet p(100, 40);
  p.drink();
  TEST_ASSERT_EQUAL_UINT8(65, p.thirst());
}

void test_play(void) {
  Pet p(100, 100, 40);
  p.play();
  TEST_ASSERT_EQUAL_UINT8(65, p.fun());
}

void test_drink_play_clamp(void) {
  Pet a(100, 90);   a.drink(); TEST_ASSERT_EQUAL_UINT8(100, a.thirst());
  Pet b(100, 100, 90); b.play(); TEST_ASSERT_EQUAL_UINT8(100, b.fun());
}

void test_clean_restores_hygiene(void) {
  Pet p(100, 100, 100, 40);
  p.clean();
  TEST_ASSERT_EQUAL_UINT8(80, p.hygiene());  // 40 + CLEAN_AMOUNT
}

// A cuddle (play-and-games D8b): clamped +Fun, no weight burn, not a care action.
void test_add_fun_clamps_and_is_not_a_play(void) {
  Pet p(100, 100, 50, 100);
  const uint8_t w = p.weight();
  p.addFun(3);
  TEST_ASSERT_EQUAL_UINT8(53, p.fun());
  TEST_ASSERT_EQUAL_UINT8(w, p.weight());
  p.addFun(200);
  TEST_ASSERT_EQUAL_UINT8(100, p.fun());
}

// ---- meal / snack / weight ----

void test_snack_and_play_weight(void) {
  Pet p(50, 100, 40, 100);
  p.snack();
  TEST_ASSERT_EQUAL_UINT8(55, p.fun());
  TEST_ASSERT_EQUAL_UINT8(60, p.hunger());
  TEST_ASSERT_EQUAL_UINT8(Pet::WEIGHT_START + 2, p.weight());
  p.play();
  TEST_ASSERT_EQUAL_UINT8(Pet::WEIGHT_START + 1, p.weight());
  p.meal();                                       // a meal leaves weight alone
  TEST_ASSERT_EQUAL_UINT8(Pet::WEIGHT_START + 1, p.weight());
  CareState s = p.state(); s.weight = Pet::WEIGHT_MAX; p.restore(s);
  p.snack();
  TEST_ASSERT_EQUAL_UINT8(Pet::WEIGHT_MAX, p.weight());     // clamped high
  s.weight = Pet::WEIGHT_MIN; p.restore(s);
  p.play();
  TEST_ASSERT_EQUAL_UINT8(Pet::WEIGHT_MIN, p.weight());     // clamped low
}

// ---- poop mechanic ----

void test_poop_spawns_on_timer(void) {
  Pet p;
  p.update(Pet::POOP_INTERVAL_MS);
  TEST_ASSERT_EQUAL_UINT8(1, p.poopCount());
}

void test_poop_count_caps(void) {
  Pet p;
  p.update(Pet::POOP_INTERVAL_MS * (Pet::MAX_POOP + 3));
  TEST_ASSERT_EQUAL_UINT8(Pet::MAX_POOP, p.poopCount());
}

void test_poop_spawn_drops_hygiene(void) {
  Pet p;                                  // start hygiene 100
  p.update(Pet::POOP_INTERVAL_MS);        // 1 poop; hygiene drops only by the poop penalty
  TEST_ASSERT_EQUAL_UINT8(100 - Pet::POOP_SPAWN_PENALTY, p.hygiene());
}

void test_poop_ticks_count_at_cap(void) {
  Pet p(100, 100, 100, 40);
  p.load(100, 100, 100, 40, Pet::MAX_POOP);   // 4 poops showing, Hygiene 40
  p.update(Pet::POOP_INTERVAL_MS);
  TEST_ASSERT_EQUAL_UINT8(Pet::MAX_POOP, p.poopCount());   // no fifth poop
  TEST_ASSERT_EQUAL_UINT8(25, p.hygiene());                // but the tick still costs 15
}

void test_hygiene_empties_in_seven_ticks(void) {
  Pet p;                                       // Hygiene 100, never cleaned
  p.update(Pet::POOP_INTERVAL_MS * 6);
  TEST_ASSERT_EQUAL_UINT8(10, p.hygiene());
  p.update(Pet::POOP_INTERVAL_MS);             // 7th tick
  TEST_ASSERT_EQUAL_UINT8(0, p.hygiene());
  TEST_ASSERT_EQUAL_UINT8(Pet::MAX_POOP, p.poopCount());
}

void test_clean_removes_all_poop(void) {
  Pet p;
  p.update(Pet::POOP_INTERVAL_MS * 3);    // a few poops
  TEST_ASSERT_TRUE(p.poopCount() > 0);
  p.clean();
  TEST_ASSERT_EQUAL_UINT8(0, p.poopCount());
}

void test_clean_resets_poop_timer(void) {
  Pet p;
  p.update(Pet::POOP_INTERVAL_MS);
  p.clean();
  p.update(Pet::POOP_INTERVAL_MS - 1);    // not quite a full interval since clean
  TEST_ASSERT_EQUAL_UINT8(0, p.poopCount());
}

// ---- emotions: existing ----

void test_emotion_happy_default(void) {
  ASSERT_EMOTION(Emotion::Happy, Pet(100));
}

void test_emotion_hungry_boundary(void) {
  ASSERT_EMOTION(Emotion::Happy, Pet(30));
  ASSERT_EMOTION(Emotion::Hungry, Pet(29));
}

void test_emotion_sad_boundary(void) {
  ASSERT_EMOTION(Emotion::Hungry, Pet(15));
  ASSERT_EMOTION(Emotion::Sad, Pet(14));
}

void test_emotion_excited_then_expires(void) {
  Pet p(50);
  p.meal();
  ASSERT_EMOTION(Emotion::Excited, p);
  p.update(Pet::EXCITED_MS);
  ASSERT_EMOTION(Emotion::Happy, p);
}

void test_emotion_excited_on_drink_and_play(void) {
  Pet a(100, 50); a.drink(); ASSERT_EMOTION(Emotion::Excited, a);
  Pet b(100, 100, 50); b.play(); ASSERT_EMOTION(Emotion::Excited, b);
}

void test_emotion_sick_from_hunger(void) {
  Pet p(0);
  ASSERT_EMOTION(Emotion::Sad, p);
  p.update(Pet::SICK_MS);
  ASSERT_EMOTION(Emotion::Sick, p);
}

void test_idle_no_daytime_nap(void) {
  Pet p(100);
  p.update(Pet::NIGHT_WAKE_MS * 5);   // long idle by day → stays content, no nap
  ASSERT_EMOTION(Emotion::Happy, p);
}

void test_emotion_reading(void) {
  Pet p(5);
  p.read();
  ASSERT_EMOTION(Emotion::Reading, p);
  p.update(Pet::READING_MS);
  ASSERT_EMOTION(Emotion::Sad, p);
}

// ---- emotions: new needs ----

void test_emotion_thirsty(void) {
  ASSERT_EMOTION(Emotion::Happy, Pet(100, 30));
  ASSERT_EMOTION(Emotion::Thirsty, Pet(100, 29));
}

void test_emotion_bored(void) {
  ASSERT_EMOTION(Emotion::Bored, Pet(100, 100, 29));
}

void test_emotion_dirty(void) {
  ASSERT_EMOTION(Emotion::Dirty, Pet(100, 100, 100, 29));
}

void test_emotion_lowest_need_wins(void) {
  ASSERT_EMOTION(Emotion::Bored, Pet(100, 20, 10, 100));  // fun lower than thirst
}

void test_emotion_tie_breaks_by_statid(void) {
  ASSERT_EMOTION(Emotion::Thirsty, Pet(100, 20, 20, 100));  // Thirst precedes Fun
}

void test_emotion_sick_from_hygiene(void) {
  Pet p(100, 100, 100, 0);
  ASSERT_EMOTION(Emotion::Dirty, p);
  p.update(Pet::SICK_MS);
  ASSERT_EMOTION(Emotion::Sick, p);
}

void test_sick_latches_and_two_cares_cure(void) {
  Pet p(0);
  p.update(Pet::SICK_MS - 1);
  TEST_ASSERT_FALSE(p.sick());
  p.update(1);
  ASSERT_EMOTION(Emotion::Sick, p);
  p.meal();                                     // fills Hunger, but one care action is not enough
  p.update(Pet::EXCITED_MS);
  TEST_ASSERT_TRUE(p.sick());
  ASSERT_EMOTION(Emotion::Sick, p);             // the stat alone does not cure
  p.drink();                                    // second care action cures
  TEST_ASSERT_FALSE(p.sick());
  TEST_ASSERT_EQUAL_UINT16(0, p.state().zeroMin);
  TEST_ASSERT_EQUAL_UINT16(0, p.state().sickMin);
}

void test_medicine_cures_and_is_noop_when_well(void) {
  Pet p(0);
  p.medicine();                                 // not sick: nothing happens
  p.update(Pet::SICK_MS);
  TEST_ASSERT_TRUE(p.sick());
  p.medicine();
  TEST_ASSERT_FALSE(p.sick());
  p.update(Pet::SICK_MS - 1);                   // Hunger still 0: onset restarts from zero
  TEST_ASSERT_FALSE(p.sick());
}

void test_fed_in_time_resets_onset(void) {
  Pet p(0);
  p.update(Pet::SICK_MS - 600000);              // 1 h 50 min at zero
  p.meal();
  p.update(Pet::EXCITED_MS);
  TEST_ASSERT_EQUAL_UINT16(0, p.state().zeroMin);
  p.update(Pet::SICK_MS - 600000);              // would be sick if the timer had carried over
  TEST_ASSERT_FALSE(p.sick());
}

void test_day_sick_goes_to_grandma_and_call_home(void) {
  Pet p(0, 12, 70, 0);
  CareState st = p.state(); st.weight = 31; p.restore(st);
  const uint8_t w = p.weight();
  p.update(Pet::SICK_MS);
  TEST_ASSERT_TRUE(p.sick());
  p.update(Pet::AWAY_AFTER_SICK_MS - 1);
  TEST_ASSERT_TRUE(p.presence() == Presence::Home);
  p.update(1);
  TEST_ASSERT_TRUE(p.presence() == Presence::Grandma);
  const CareState gone = p.state();
  p.update(Pet::DECAY_INTERVAL_MS * 500);       // the world is paused while away
  p.meal(); p.snack(); p.play(); p.clean();     // and care is a no-op
  TEST_ASSERT_EQUAL_UINT8(gone.hunger, p.hunger());
  TEST_ASSERT_EQUAL_UINT8(gone.poop, p.poopCount());
  TEST_ASSERT_EQUAL_UINT8(w, p.weight());
  p.load(0, 12, 70, 0, 3);                      // the spec's example needs, as they stood at grandma's
  p.callHome();
  TEST_ASSERT_TRUE(p.presence() == Presence::Home);
  TEST_ASSERT_FALSE(p.sick());
  TEST_ASSERT_EQUAL_UINT8(50, p.hunger());
  TEST_ASSERT_EQUAL_UINT8(50, p.thirst());
  TEST_ASSERT_EQUAL_UINT8(70, p.fun());
  TEST_ASSERT_EQUAL_UINT8(50, p.hygiene());
  TEST_ASSERT_EQUAL_UINT8(0, p.poopCount());
  TEST_ASSERT_EQUAL_UINT8(w, p.weight());
}

// ---- school ----

void test_school_quarter_speed_and_home_early(void) {
  Pet home(100, 100, 100, 100), school(100, 100, 100, 100);
  school.setSchool(true);
  TEST_ASSERT_TRUE(school.presence() == Presence::School);
  for (int i = 0; i < 240; i++) school.update(60000);   // 4 h in 1-min frames (remainder carry)
  home.update(3600000);                                  // 1 h at home
  TEST_ASSERT_EQUAL_UINT8(home.hunger(), school.hunger());
  TEST_ASSERT_EQUAL_UINT8(home.hygiene(), school.hygiene());
  school.meal();                                         // care is a no-op at school
  TEST_ASSERT_EQUAL_UINT8(home.hunger(), school.hunger());
  school.callHome();                                     // home early, for the rest of the window
  TEST_ASSERT_TRUE(school.presence() == Presence::Home);
  school.setSchool(true);
  TEST_ASSERT_TRUE(school.presence() == Presence::Home);
  school.setSchool(false);                               // window ends -> next school day leaves again
  school.setSchool(true);
  TEST_ASSERT_TRUE(school.presence() == Presence::School);
}

// ---- night sleep ----

void test_night_sleep_pauses_world(void) {
  Pet p(50, 50, 50, 50);
  p.setNight(true);
  p.update(Pet::NIGHT_WAKE_MS + Pet::DECAY_INTERVAL_MS * 50);  // asleep, lots of time
  ASSERT_EMOTION(Emotion::Sleepy, p);
  TEST_ASSERT_EQUAL_UINT8(50, p.hunger());      // decay frozen while asleep
  TEST_ASSERT_EQUAL_UINT8(50, p.hygiene());
  TEST_ASSERT_EQUAL_UINT8(0, p.poopCount());    // no poop at night
}

void test_night_wake_on_action(void) {
  Pet p(50, 50, 50, 50);
  p.setNight(true);
  p.meal();                                     // care action opens the wake window
  TEST_ASSERT_FALSE(p.nightSleeping());
  p.update(Pet::DECAY_INTERVAL_MS);             // within the window → normal decay
  TEST_ASSERT_EQUAL_UINT8(99, p.hunger());      // meal fills to 100, then - 1 decay
  p.update(Pet::NIGHT_WAKE_MS);                 // window elapses → back to sleep
  TEST_ASSERT_TRUE(p.nightSleeping());
}

void test_boot_at_night_sleeps_at_once(void) {
  Pet p(50, 50, 50, 50);
  p.setNight(true);                             // a boot inside the night (first input: the level)
  TEST_ASSERT_FALSE(p.nightSleeping());         // the fresh wake window...
  p.sleepNow();                                 // ...is skipped by the boot (power-saving 6.2)
  TEST_ASSERT_TRUE(p.nightSleeping());
  p.update(Pet::DECAY_INTERVAL_MS * 3);         // no need changes while it sleeps
  TEST_ASSERT_EQUAL_UINT8(50, p.hunger());
  TEST_ASSERT_EQUAL_UINT8(50, p.fun());
  TEST_ASSERT_FALSE(p.tucked());                // not a tuck-in, not care
}

void test_night_off_is_normal(void) {
  Pet p(50, 50, 50, 50);                        // nightMode defaults false
  p.update(Pet::DECAY_INTERVAL_MS);
  TEST_ASSERT_FALSE(p.nightSleeping());
  TEST_ASSERT_EQUAL_UINT8(49, p.hunger());      // decays as usual
}

void test_missed_bedtime_grumpy_morning(void) {
  Pet p(100, 100, 100, 100);
  p.setNight(false);                            // boot by day (level only)
  p.setNight(true);                             // bedtime
  p.update(Pet::TUCK_GRACE_MS);                 // nobody tucks it in for an hour
  TEST_ASSERT_EQUAL_UINT8(100, p.hunger());     // night still pauses the world
  p.setNight(false);                            // wake
  ASSERT_EMOTION(Emotion::Grumpy, p);
  const uint8_t fun = p.fun();
  p.update(60000);
  p.play();                                     // any care action ends it
  p.update(Pet::EXCITED_MS);
  ASSERT_EMOTION(Emotion::Happy, p);
  TEST_ASSERT_EQUAL_UINT8(fun > 75 ? 100 : fun + Pet::PLAY_AMOUNT, p.fun());   // exactly what play gives

  p.setNight(true);                             // next night: tucked in within the hour
  p.tuckIn();
  TEST_ASSERT_TRUE(p.nightSleeping());          // sleeps at once
  p.update(Pet::TUCK_GRACE_MS * 3);
  p.setNight(false);
  ASSERT_EMOTION(Emotion::Happy, p);
}

// ---- boot catch-up ----

void test_catch_up_floor_and_not_sick(void) {
  Pet p(30, 10, 100, 100);
  p.catchUp(4UL * 3600000);                     // 4 h of world time
  TEST_ASSERT_EQUAL_UINT8(25, p.hunger());      // stops at one heart
  TEST_ASSERT_EQUAL_UINT8(10, p.thirst());      // already below the floor: untouched
  TEST_ASSERT_EQUAL_UINT8(50, p.fun());         // 100 - 50 steps
  TEST_ASSERT_EQUAL_UINT8(3, p.poopCount());    // 3 poop ticks in 4 h
  TEST_ASSERT_EQUAL_UINT8(55, p.hygiene());
  TEST_ASSERT_FALSE(p.sick());
  TEST_ASSERT_EQUAL_UINT16(0, p.state().zeroMin);
}

// ---- persistence ----

void test_load_restores_state(void) {
  Pet p;
  p.load(40, 55, 60, 25, 2);
  TEST_ASSERT_EQUAL_UINT8(40, p.hunger());
  TEST_ASSERT_EQUAL_UINT8(55, p.thirst());
  TEST_ASSERT_EQUAL_UINT8(60, p.fun());
  TEST_ASSERT_EQUAL_UINT8(25, p.hygiene());
  TEST_ASSERT_EQUAL_UINT8(2,  p.poopCount());
}

void test_load_clamps_corrupt(void) {
  Pet p;
  p.load(200, 200, 200, 200, 99);            // out-of-range (corrupt NVS)
  TEST_ASSERT_EQUAL_UINT8(100, p.hunger());
  TEST_ASSERT_EQUAL_UINT8(Pet::MAX_POOP, p.poopCount());
}

void test_state_round_trip_and_clamp(void) {
  Pet p;
  CareState s = p.state();
  TEST_ASSERT_EQUAL_UINT8(Pet::WEIGHT_START, s.weight);
  s.hunger = 40; s.poop = 2; s.weight = 33; s.away = true; s.sickCares = 1; s.sickMin = 90;
  p.restore(s);
  const CareState r = p.state();
  TEST_ASSERT_EQUAL_UINT8(40, r.hunger);
  TEST_ASSERT_EQUAL_UINT8(33, r.weight);
  TEST_ASSERT_TRUE(r.away);
  TEST_ASSERT_EQUAL_UINT16(90, r.sickMin);
  p.load(10, 10, 10, 10, 0);                 // load() keeps the non-need fields
  TEST_ASSERT_TRUE(p.state().away);
  s.weight = 0; s.sickCares = 9; s.sickMin = 60000;   // corrupt NVS
  p.restore(s);
  TEST_ASSERT_EQUAL_UINT8(Pet::WEIGHT_MIN, p.weight());
  TEST_ASSERT_EQUAL_UINT8(Pet::CURE_CARE_ACTIONS, p.state().sickCares);
  TEST_ASSERT_EQUAL_UINT16(Pet::SICK_MIN_MAX, p.state().sickMin);
}

// ---- wishes (books-tricks-wishes D7) ----

void test_wish_none_when_all_needs_fine(void) {
  TEST_ASSERT_EQUAL(int(Wish::None), int(Pet(100, 100, 100, 100).wish()));
  TEST_ASSERT_EQUAL(int(Wish::None), int(Pet(40, 40, 40, 40).wish()));   // exactly the threshold: no wish
  TEST_ASSERT_EQUAL(int(Pet::WISH_THRESHOLD), 40);
}

void test_wish_below_threshold_per_need(void) {
  TEST_ASSERT_EQUAL(int(Wish::Food),  int(Pet(39, 100, 100, 100).wish()));   // 39: a wish
  TEST_ASSERT_EQUAL(int(Wish::Drink), int(Pet(100, 35, 100, 100).wish()));
  TEST_ASSERT_EQUAL(int(Wish::Play),  int(Pet(100, 100, 39, 100).wish()));
  TEST_ASSERT_EQUAL(int(Wish::Clean), int(Pet(100, 100, 100, 39).wish()));
}

void test_wish_comes_before_the_sad_face(void) {
  Pet p(100, 35, 100, 100);   // 30 <= Thirst < 40: asks, but the face is still content
  TEST_ASSERT_EQUAL(int(Wish::Drink), int(p.wish()));
  ASSERT_EMOTION(Emotion::Happy, p);
}

void test_wish_lowest_need_wins_and_ties_by_statid(void) {
  TEST_ASSERT_EQUAL(int(Wish::Play), int(Pet(35, 30, 10, 20).wish()));       // fun is the lowest
  TEST_ASSERT_EQUAL(int(Wish::Food), int(Pet(20, 100, 20, 100).wish()));     // Hunger precedes Fun
  TEST_ASSERT_EQUAL(int(Wish::Drink), int(Pet(100, 20, 20, 20).wish()));     // Thirst precedes Fun and Hygiene
}

void test_wish_medicine_when_sick(void) {
  Pet p(100, 100, 100, 10);
  TEST_ASSERT_EQUAL(int(Wish::Clean), int(p.wish()));
  CareState s = p.state(); s.sick = true; p.restore(s);
  TEST_ASSERT_EQUAL(int(Wish::Medicine), int(p.wish()));   // sick: medicine, not soap
  p.load(100, 100, 100, 100, 0);                           // sick even with every need fine
  TEST_ASSERT_EQUAL(int(Wish::Medicine), int(p.wish()));
  p.medicine();                                            // medicine cures it at once
  TEST_ASSERT_FALSE(p.sick());
  TEST_ASSERT_EQUAL(int(Wish::None), int(p.wish()));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_decay_tick);
  RUN_TEST(test_add_fun_clamps_and_is_not_a_play);
  RUN_TEST(test_meal);
  RUN_TEST(test_meal_clamp);
  RUN_TEST(test_meal_partial_clamp);
  RUN_TEST(test_decay_clamp_zero);
  RUN_TEST(test_thirst_decay_tick);
  RUN_TEST(test_fun_decay_tick);
  RUN_TEST(test_hygiene_not_timed);
  RUN_TEST(test_all_stats_decay_together);
  RUN_TEST(test_drink);
  RUN_TEST(test_play);
  RUN_TEST(test_drink_play_clamp);
  RUN_TEST(test_clean_restores_hygiene);
  RUN_TEST(test_snack_and_play_weight);
  RUN_TEST(test_poop_spawns_on_timer);
  RUN_TEST(test_poop_count_caps);
  RUN_TEST(test_poop_spawn_drops_hygiene);
  RUN_TEST(test_poop_ticks_count_at_cap);
  RUN_TEST(test_hygiene_empties_in_seven_ticks);
  RUN_TEST(test_clean_removes_all_poop);
  RUN_TEST(test_clean_resets_poop_timer);
  RUN_TEST(test_emotion_happy_default);
  RUN_TEST(test_emotion_hungry_boundary);
  RUN_TEST(test_emotion_sad_boundary);
  RUN_TEST(test_emotion_excited_then_expires);
  RUN_TEST(test_emotion_excited_on_drink_and_play);
  RUN_TEST(test_emotion_sick_from_hunger);
  RUN_TEST(test_idle_no_daytime_nap);
  RUN_TEST(test_emotion_reading);
  RUN_TEST(test_emotion_thirsty);
  RUN_TEST(test_emotion_bored);
  RUN_TEST(test_emotion_dirty);
  RUN_TEST(test_emotion_lowest_need_wins);
  RUN_TEST(test_emotion_tie_breaks_by_statid);
  RUN_TEST(test_emotion_sick_from_hygiene);
  RUN_TEST(test_sick_latches_and_two_cares_cure);
  RUN_TEST(test_medicine_cures_and_is_noop_when_well);
  RUN_TEST(test_fed_in_time_resets_onset);
  RUN_TEST(test_day_sick_goes_to_grandma_and_call_home);
  RUN_TEST(test_school_quarter_speed_and_home_early);
  RUN_TEST(test_night_sleep_pauses_world);
  RUN_TEST(test_night_wake_on_action);
  RUN_TEST(test_boot_at_night_sleeps_at_once);
  RUN_TEST(test_night_off_is_normal);
  RUN_TEST(test_missed_bedtime_grumpy_morning);
  RUN_TEST(test_catch_up_floor_and_not_sick);
  RUN_TEST(test_load_restores_state);
  RUN_TEST(test_load_clamps_corrupt);
  RUN_TEST(test_state_round_trip_and_clamp);
  RUN_TEST(test_stage_rate_speeds_decay);
  RUN_TEST(test_stage_rate_leaves_sick_timer);
  RUN_TEST(test_stage_nap_pauses_and_wakes);
  RUN_TEST(test_stepped_gap_matches_one_second_steps);
  RUN_TEST(test_wish_none_when_all_needs_fine);
  RUN_TEST(test_wish_below_threshold_per_need);
  RUN_TEST(test_wish_comes_before_the_sad_face);
  RUN_TEST(test_wish_lowest_need_wins_and_ties_by_statid);
  RUN_TEST(test_wish_medicine_when_sick);
  return UNITY_END();
}
