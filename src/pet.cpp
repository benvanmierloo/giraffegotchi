#include "pet.h"

static uint32_t satAdd(uint32_t a, uint32_t b) {
  return (a > UINT32_MAX - b) ? UINT32_MAX : a + b;  // saturate, no overflow
}

Pet::Pet(uint8_t hunger, uint8_t thirst, uint8_t fun, uint8_t hygiene) {
  stats_[int(StatId::Hunger)]  = hunger;
  stats_[int(StatId::Thirst)]  = thirst;
  stats_[int(StatId::Fun)]     = fun;
  stats_[int(StatId::Hygiene)] = hygiene;
}

static uint8_t clampU8(uint8_t v, uint8_t lo, uint8_t hi) { return v < lo ? lo : v > hi ? hi : v; }

CareState Pet::state() const {
  CareState s;
  s.hunger = hunger(); s.thirst = thirst(); s.fun = fun(); s.hygiene = hygiene();
  s.poop          = poop_;
  s.weight        = weight_;
  s.sick          = sick_;
  s.away          = away_;
  s.tucked        = tucked_;
  s.missedBedtime = missedBedtime_;
  s.sickCares     = sickCares_;
  s.zeroMin       = (uint16_t)(zeroMs_ / 60000);
  s.sickMin       = (uint16_t)(sickMs_ / 60000);
  return s;
}

void Pet::restore(const CareState& s) {
  stats_[int(StatId::Hunger)]  = clampU8(s.hunger,  0, 100);
  stats_[int(StatId::Thirst)]  = clampU8(s.thirst,  0, 100);
  stats_[int(StatId::Fun)]     = clampU8(s.fun,     0, 100);
  stats_[int(StatId::Hygiene)] = clampU8(s.hygiene, 0, 100);
  poop_          = clampU8(s.poop, 0, MAX_POOP);
  weight_        = clampU8(s.weight, WEIGHT_MIN, WEIGHT_MAX);
  sick_          = s.sick;
  away_          = s.away;
  tucked_        = s.tucked;
  missedBedtime_ = s.missedBedtime;
  sickCares_     = clampU8(s.sickCares, 0, CURE_CARE_ACTIONS);
  zeroMs_        = (uint32_t)(s.zeroMin > ZERO_MIN_MAX ? ZERO_MIN_MAX : s.zeroMin) * 60000;
  sickMs_        = (uint32_t)(s.sickMin > SICK_MIN_MAX ? SICK_MIN_MAX : s.sickMin) * 60000;
}

void Pet::load(uint8_t hunger, uint8_t thirst, uint8_t fun, uint8_t hygiene, uint8_t poop) {
  CareState s = state();
  s.hunger = hunger; s.thirst = thirst; s.fun = fun; s.hygiene = hygiene; s.poop = poop;
  restore(s);
}

void Pet::add(StatId s, uint8_t amount) {
  uint16_t v = (uint16_t)stats_[int(s)] + amount;
  stats_[int(s)] = v > 100 ? 100 : (uint8_t)v;
}

// Every care action goes through here (kind-care-rules D4).
void Pet::careHook() {
  sinceFeed_ = 0;   // any care action triggers the Excited reaction (and the night wake window)
  grumpyMs_  = 0;   // any care action cheers up a grumpy morning
  stageNap_  = false;   // and ends a baby's daytime nap
  if (sick_ && ++sickCares_ >= CURE_CARE_ACTIONS) recover();   // 2 care actions cure
}

void Pet::recover() {
  sick_ = false;
  sickCares_ = 0;
  zeroMs_ = 0;      // the 2 h onset restarts from zero, even if a need is still empty
  sickMs_ = 0;
}

void Pet::medicine() {
  if (!sick_ || presence() != Presence::Home) return;
  sinceFeed_ = 0;   // reaction + wake window, but medicine is not a care action
  recover();
}

void Pet::addWeight(int delta) {
  const int w = (int)weight_ + delta;
  weight_ = (uint8_t)(w < WEIGHT_MIN ? WEIGHT_MIN : w > WEIGHT_MAX ? WEIGHT_MAX : w);
}

void Pet::meal()  { if (presence() != Presence::Home) return; add(StatId::Hunger, MEAL_AMOUNT); careHook(); }
void Pet::drink() { if (presence() != Presence::Home) return; add(StatId::Thirst, DRINK_AMOUNT); careHook(); }
void Pet::play()  { if (presence() != Presence::Home) return; add(StatId::Fun, PLAY_AMOUNT); addWeight(-(int)PLAY_WEIGHT); careHook(); }

void Pet::snack() {
  if (presence() != Presence::Home) return;
  add(StatId::Fun, SNACK_FUN);
  add(StatId::Hunger, SNACK_HUNGER);
  addWeight(SNACK_WEIGHT);
  careHook();
}

void Pet::addFun(uint8_t n) {
  if (presence() != Presence::Home) return;
  add(StatId::Fun, n);
}

void Pet::clean() {
  if (presence() != Presence::Home) return;
  poop_ = 0;
  poopAccum_ = 0;                         // next poop is a full interval away
  add(StatId::Hygiene, CLEAN_AMOUNT);
  careHook();
}

void Pet::tuckIn() {
  if (presence() != Presence::Home || !nightMode_) return;
  tucked_ = true;
  careHook();                   // counts as care (recovery, grumpy clear)...
  sinceFeed_ = NIGHT_WAKE_MS;   // ...but sleeps at once instead of the Excited window
}

void Pet::sleepNow() {
  if (sinceFeed_ < NIGHT_WAKE_MS) sinceFeed_ = NIGHT_WAKE_MS;   // (only the wake window: nothing else changes)
}

void Pet::setNight(bool night) {
  if (!nightKnown_) {           // first input after boot: the level only, not an edge
    nightKnown_ = true;
    nightMode_  = night;
    if (!night) { tucked_ = false; missedBedtime_ = false; }   // booted by day: last night is over
    return;
  }
  if (night == nightMode_) return;
  nightMode_ = night;
  nightElapsed_ = 0;
  if (night) {                  // bedtime: a fresh night (clears a stale flag from an outage)
    tucked_ = false;
    missedBedtime_ = false;
    grumpyMs_ = 0;
  } else {                      // wake: a missed bedtime makes a grumpy morning (mood only)
    if (missedBedtime_) grumpyMs_ = GRUMPY_MS;
    missedBedtime_ = false;
    tucked_ = false;
  }
}

void Pet::read() { if (presence() == Presence::Home) sinceRead_ = 0; }

void Pet::setSchool(bool inWindow) {
  if (!inWindow) homeEarly_ = false;        // the early return lasts until the window ends
  if (inWindow != schoolWindow_) schoolRem_ = 0;
  schoolWindow_ = inWindow;
}

void Pet::callHome() {
  if (!away_) {                             // from school: home for the rest of this window
    if (presence() == Presence::School) { homeEarly_ = true; sinceFeed_ = 0; }
    return;
  }
  for (uint8_t i = 0; i < STAT_COUNT; i++)
    if (stats_[i] < HOME_MIN_NEED) stats_[i] = HOME_MIN_NEED;
  poop_ = 0;
  poopAccum_ = 0;
  accum_ = 0;
  sick_ = false;
  sickCares_ = 0;
  zeroMs_ = 0;
  sickMs_ = 0;
  away_ = false;                            // weight is untouched: nothing is lost
  sinceFeed_ = 0;                           // happy to be home
}

void Pet::update(uint32_t elapsedMs) {
  // These always advance — they track the wake window and reading/excited state.
  sinceFeed_ = satAdd(sinceFeed_, elapsedMs);
  sinceRead_ = satAdd(sinceRead_, elapsedMs);

  // Bedtime bookkeeping runs on real time, also while the world is paused (D6).
  if (nightMode_ && !tucked_ && !away_ && !missedBedtime_) {
    nightElapsed_ = satAdd(nightElapsed_, elapsedMs);
    if (nightElapsed_ >= TUCK_GRACE_MS) missedBedtime_ = true;
  }
  if (grumpyMs_ && !nightMode_) grumpyMs_ = grumpyMs_ > elapsedMs ? grumpyMs_ - elapsedMs : 0;

  // At grandma's the world is paused: no decay, poop or sickness.
  if (away_) return;

  // While sleeping for the night, the world pauses: no poop, no decay, no
  // sickness — so the owner never wakes to a sick giraffe.
  if (nightSleeping()) return;

  // One world clock (D2): everything below consumes world time. At school it
  // runs at 1/4 speed, with the remainder carried so no milliseconds are lost.
  uint32_t worldMs = elapsedMs;
  if (presence() == Presence::School) {
    const uint64_t real = (uint64_t)schoolRem_ + elapsedMs;
    worldMs    = (uint32_t)(real / SCHOOL_SLOWDOWN);
    schoolRem_ = (uint32_t)(real % SCHOOL_SLOWDOWN);
  }

  // Poop spawns on its own timer; each appearance knocks Hygiene down once.
  poopAccum_ += worldMs;
  while (poopAccum_ >= poopInterval()) {
    poopAccum_ -= poopInterval();
    if (poop_ < MAX_POOP) poop_++;
    // The tick costs Hygiene even at the cap (no fifth poop), so it can reach 0.
    uint8_t& hy = stats_[int(StatId::Hygiene)];
    hy = hy > POOP_SPAWN_PENALTY ? (uint8_t)(hy - POOP_SPAWN_PENALTY) : 0;
  }

  // Hunger/Thirst/Fun decay on a shared accumulator. Hygiene is NOT timed —
  // it only drops from poop, so its meter moves at a similar pace to the rest.
  accum_ += worldMs;
  while (accum_ >= decayInterval()) {
    accum_ -= decayInterval();
    for (uint8_t i = 0; i < STAT_COUNT; i++) {
      if (i == int(StatId::Hygiene)) continue;
      stats_[i] = stats_[i] > DECAY_STEP ? (uint8_t)(stats_[i] - DECAY_STEP) : 0;
    }
  }

  // Sickness (D3): the onset timer runs while Hunger or Hygiene is at 0 and resets
  // when neither is. At SICK_MS the pet becomes sick and STAYS sick until cured
  // (medicine / care actions); time sick then accumulates.
  if (sick_) {
    sickMs_ = satAdd(sickMs_, worldMs);
  } else {
    const bool empty = stats_[int(StatId::Hunger)] == 0 || stats_[int(StatId::Hygiene)] == 0;
    zeroMs_ = empty ? satAdd(zeroMs_, worldMs) : 0;
    if (zeroMs_ >= SICK_MS) {
      sick_ = true;
      sickCares_ = 0;
      sickMs_ = zeroMs_ - SICK_MS;   // the part of this step past the onset already counts as sick
      zeroMs_ = SICK_MS;
    }
  }
  // Sick for a whole day => off to grandma's (never dies). The clock stops from here.
  if (sick_ && sickMs_ >= AWAY_AFTER_SICK_MS) {
    away_ = true;
    sickMs_ = AWAY_AFTER_SICK_MS;
  }
}

// Lower v by d, but never below CATCHUP_FLOOR; a value already at/below it stays.
static uint8_t floorSub(uint8_t v, uint32_t d) {
  if (v <= Pet::CATCHUP_FLOOR) return v;
  return (uint32_t)(v - Pet::CATCHUP_FLOOR) > d ? (uint8_t)(v - d) : Pet::CATCHUP_FLOOR;
}

void Pet::catchUp(uint32_t worldMs) {
  if (away_ || worldMs == 0) return;      // at grandma's nothing is caught up
  const uint64_t p = (uint64_t)poopAccum_ + worldMs;
  const uint32_t ticks = (uint32_t)(p / poopInterval());
  poopAccum_ = (uint32_t)(p % poopInterval());
  uint8_t& hy = stats_[int(StatId::Hygiene)];
  for (uint32_t i = 0; i < ticks; i++) {
    if (poop_ < MAX_POOP) poop_++;
    hy = floorSub(hy, POOP_SPAWN_PENALTY);
  }
  const uint64_t a = (uint64_t)accum_ + worldMs;
  const uint32_t steps = (uint32_t)(a / decayInterval());
  accum_ = (uint32_t)(a % decayInterval());
  for (uint8_t i = 0; i < STAT_COUNT; i++)
    if (i != int(StatId::Hygiene)) stats_[i] = floorSub(stats_[i], steps * DECAY_STEP);
}

// Asleep = the offline nap, or the night window with no care action recently
// (a feed/drink/play/clean wakes it for NIGHT_WAKE_MS, then it sleeps again).
bool Pet::nightSleeping() const {
  return napMode_ || stageNap_ || (nightMode_ && sinceFeed_ >= NIGHT_WAKE_MS);
}

Emotion Pet::emotion() const {
  if (sinceRead_ < READING_MS)       return Emotion::Reading;  // user-initiated, top priority
  if (sinceFeed_ < EXCITED_MS)       return Emotion::Excited;
  if (nightSleeping())               return Emotion::Sleepy;   // night sleep outranks needs/sick
  if (sick_)                         return Emotion::Sick;
  if (hunger() < CRITICAL_THRESHOLD) return Emotion::Sad;      // hunger keeps its critical tier

  // Otherwise the lowest stat below LOW_THRESHOLD wins (ties -> earlier StatId).
  int worst = -1;
  uint8_t worstVal = LOW_THRESHOLD;
  for (uint8_t i = 0; i < STAT_COUNT; i++) {
    if (stats_[i] < worstVal) { worstVal = stats_[i]; worst = i; }
  }
  switch (worst) {
    case int(StatId::Hunger):  return Emotion::Hungry;
    case int(StatId::Thirst):  return Emotion::Thirsty;
    case int(StatId::Fun):     return Emotion::Bored;
    case int(StatId::Hygiene): return Emotion::Dirty;
    default: break;  // no stat below threshold
  }
  if (grumpyMs_ > 0) return Emotion::Grumpy;   // only "slightly": never hides a real need

  return Emotion::Happy;   // idle by day = content (Sleepy is night-only now)
}

Wish Pet::wish() const {
  if (sick_) return Wish::Medicine;

  // Same scan as emotion(), with the gentler WISH_THRESHOLD (ties -> earlier StatId).
  int worst = -1;
  uint8_t worstVal = WISH_THRESHOLD;
  for (uint8_t i = 0; i < STAT_COUNT; i++) {
    if (stats_[i] < worstVal) { worstVal = stats_[i]; worst = i; }
  }
  switch (worst) {
    case int(StatId::Hunger):  return Wish::Food;
    case int(StatId::Thirst):  return Wish::Drink;
    case int(StatId::Fun):     return Wish::Play;
    case int(StatId::Hygiene): return Wish::Clean;
    default: break;  // no stat below threshold
  }
  return Wish::None;
}
