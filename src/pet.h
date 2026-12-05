#pragma once
#include <stdint.h>
#include "core/care.h"   // SCHOOL_SLOWDOWN (one value for the live clock and the catch-up walk)

// Hardware-free pet state. No Arduino/TFT includes so it builds in the
// `native` test environment.

enum class Emotion {
  Happy, Hungry, Sad, Excited, Sleepy, Sick, Reading,  // original
  Thirsty, Bored, Dirty,                               // care-stat needs
  Grumpy                                               // missed bedtime: a mild morning mood
};

// Care stats, all 0..100. Order is the emotion tie-break order (earlier wins).
enum class StatId : uint8_t { Hunger, Thirst, Fun, Hygiene };

// What the pet wishes for (books-tricks-wishes D7): the thought-bubble picture that fixes its
// lowest need. Pure core: `main` decides whether a bubble may show at all (asleep, busy, away).
enum class Wish : uint8_t { None, Food, Drink, Play, Clean, Medicine };

// Where the pet is. Anything but Home hides it and turns every care action into a no-op.
enum class Presence : uint8_t { Home, School, Grandma };

// Everything saved per animal (kind-care-rules D8). A POD mirror of the save
// block; Pet::restore() clamps it, so corrupt NVS can't produce bad state.
struct CareState {
  uint8_t  hunger, thirst, fun, hygiene;  // 0..100
  uint8_t  poop;                          // 0..MAX_POOP
  uint8_t  weight;                        // WEIGHT_MIN..WEIGHT_MAX
  bool     sick;                          // latched sickness
  bool     away;                          // at grandma's
  bool     tucked;                        // tucked in tonight
  bool     missedBedtime;                 // grumpy morning pending
  uint8_t  sickCares;                     // care actions toward recovery, 0..CURE_CARE_ACTIONS
  uint16_t zeroMin;                       // sick-onset timer, minutes (<= ZERO_MIN_MAX)
  uint16_t sickMin;                       // time sick, minutes (<= SICK_MIN_MAX)
};

class Pet {
public:
  static constexpr uint8_t  STAT_COUNT         = 4;
  static constexpr uint8_t  LOW_THRESHOLD      = 30;    // stat < this => that stat's need emotion
  static constexpr uint8_t  CRITICAL_THRESHOLD = 15;    // hunger < this => Sad
  static constexpr uint8_t  WISH_THRESHOLD     = 40;    // stat < this => the pet wishes for it (a gentle hint before the sad face)
  static constexpr uint8_t  DECAY_STEP         = 1;     // each stat loses this per interval
  static constexpr uint32_t DECAY_INTERVAL_MS  = 288000; // 1 pt / 4.8 min => ~8 h to empty a full stat

  static constexpr uint8_t  MEAL_AMOUNT        = 100;   // a meal fills the tummy (Hunger -> 100)
  static constexpr uint8_t  DRINK_AMOUNT       = 25;    // +Thirst
  static constexpr uint8_t  PLAY_AMOUNT        = 25;    // +Fun
  static constexpr uint8_t  SNACK_FUN          = 15;    // snack: +Fun, +Hunger, +weight
  static constexpr uint8_t  SNACK_HUNGER       = 10;
  static constexpr uint8_t  SNACK_WEIGHT       = 2;
  static constexpr uint8_t  PLAY_WEIGHT        = 1;     // play burns this much weight
  static constexpr uint8_t  CLEAN_AMOUNT       = 40;    // +Hygiene (clean is a bigger restore)

  static constexpr uint32_t EXCITED_MS         = 2500;  // reaction window after any care action
  static constexpr uint32_t READING_MS         = 5000;  // how long a "read" lasts
  static constexpr uint32_t SICK_MS            = 7200000; // Hunger or Hygiene at 0 this long (2 h world time) => sick, and it stays sick
  static constexpr uint32_t NIGHT_WAKE_MS      = 300000;// after a night-time care action, stay awake this long, then sleep again

  static constexpr uint8_t  MAX_POOP           = 4;     // on-screen poop cap
  static constexpr uint32_t POOP_INTERVAL_MS   = 4200000; // 70 min; 7 ticks x 15 = Hygiene 100 -> 0 in ~8 h 10 min
  static constexpr uint8_t  POOP_SPAWN_PENALTY = 15;    // Hygiene lost on every poop tick, also at the MAX_POOP cap

  static constexpr uint8_t  WEIGHT_MIN         = 10;    // weight is bounded and never punishes
  static constexpr uint8_t  WEIGHT_MAX         = 40;
  static constexpr uint8_t  WEIGHT_START       = 20;
  static constexpr uint8_t  CURE_CARE_ACTIONS  = 2;     // care actions that cure a sick pet
  static constexpr uint32_t AWAY_AFTER_SICK_MS = 86400000; // sick this long (24 h world time) => grandma's
  static constexpr uint8_t  HOME_MIN_NEED     = 50;    // coming home from grandma's: each need is at least this
  static constexpr uint16_t ZERO_MIN_MAX       = 120;   // saved sick-onset timer cap (2 h)
  static constexpr uint16_t SICK_MIN_MAX       = 1440;  // saved time-sick cap (24 h)
  static constexpr uint32_t TUCK_GRACE_MS      = 3600000; // not tucked in this long after bedtime (real time) => grumpy morning
  static constexpr uint32_t GRUMPY_MS          = 1800000; // grumpy for this much awake time after wake (real time)
  static constexpr uint8_t  CATCHUP_FLOOR      = 25;    // boot catch-up never takes a need below one heart
  static constexpr uint32_t SCHOOL_SLOWDOWN    = care::SCHOOL_SLOWDOWN;  // at school the world clock runs at 1/4 speed

  Pet() = default;
  explicit Pet(uint8_t hunger, uint8_t thirst = 100, uint8_t fun = 100, uint8_t hygiene = 100);

  // Saved per-animal state (D8). restore() clamps every field and touches only
  // these fields: wall-clock inputs (night, ...) survive a species swap.
  CareState state() const;
  void restore(const CareState& s);

  // Thin wrapper over restore(): sets needs + poop, keeps every other field.
  void load(uint8_t hunger, uint8_t thirst, uint8_t fun, uint8_t hygiene, uint8_t poop);

  uint8_t hunger()    const { return stats_[int(StatId::Hunger)];  }
  uint8_t thirst()    const { return stats_[int(StatId::Thirst)];  }
  uint8_t fun()       const { return stats_[int(StatId::Fun)];     }
  uint8_t hygiene()   const { return stats_[int(StatId::Hygiene)]; }
  uint8_t poopCount() const { return poop_; }
  uint8_t weight()    const { return weight_; }

  // Current emotion, resolved by priority (see implementation).
  Emotion emotion() const;

  // What it wishes for: Medicine when sick; else the lowest of Hunger/Thirst/Fun/Hygiene below
  // WISH_THRESHOLD (ties -> earlier StatId, like emotion()); else None.
  Wish wish() const;

  // Care actions. Each clamps its stat at 100 and triggers the Excited window.
  void meal();    // Hunger -> 100, weight unchanged
  void snack();   // +Fun, +Hunger, +weight
  void drink();
  void play();
  void clean();   // removes all poop + restores Hygiene
  void addFun(uint8_t n);   // a cuddle (play-and-games D8b): clamped +Fun; not a care action, no weight, not a play
  void medicine();   // cures a sick pet; no-op otherwise
  void read();       // Reading window (outranks the rest while active)
  void callHome();   // grandma's -> home at half needs (nothing lost); school -> home early
  void tuckIn();     // night only: sleeps at once (lights out); counts as care
  void sleepNow();   // a boot inside the night: asleep at once, no wake window; not care, no need changes (power-saving 6.2)

  // Every action above is a no-op unless presence() == Home (callHome aside).
  // Grandma wins; then School while the school window is open (unless called home early).
  Presence presence() const {
    if (away_) return Presence::Grandma;
    if (schoolWindow_ && !homeEarly_) return Presence::School;
    return Presence::Home;
  }

  // Advance decay, poop spawning, and the sick/idle timers.
  void update(uint32_t elapsedMs);

  // Boot catch-up (D5): decay + poop for worldMs (already night/school-weighted
  // by care::catchUpWorldMs), never taking a need below CATCHUP_FLOOR (a need
  // already below it is left alone). No sick, away or grumpy changes.
  void catchUp(uint32_t worldMs);

  // Clock-unknown fallback (D7): main naps the pet after 2 h untouched and wakes
  // it on the next touch. The nap pauses the world like night, with no bedtime
  // bookkeeping.
  void setNap(bool nap) { napMode_ = nap; }
  bool napping() const { return napMode_; }

  // Stage care (hatch-and-grow D13). Q8 multiplier (256 = x1) on the decay and poop
  // INTERVALS only (they get shorter by the factor): the world clock itself is not sped
  // up, so the sick and grandma timers, the school slowdown and the night pause compose
  // unchanged. catchUp() uses the same intervals. Clamped to 256..1024.
  void setStageRateQ8(uint16_t q8) { rateQ8_ = q8 < 256 ? 256 : (q8 > 1024 ? 1024 : q8); }
  uint16_t stageRateQ8() const { return rateQ8_; }
  // A baby's/kid's short daytime nap (not the clock-unknown setNap): pauses the world like
  // night sleep and shows as Sleepy. Any care action ends it (careHook); main also ends it on
  // a touch and when the nap runs out. Not saved.
  void setStageNap(bool nap) { stageNap_ = nap; }
  bool stageNapping() const { return stageNap_; }

  // Driven by main from the configured bedtime..wake window (care::inNight).
  // While night-asleep, decay/poop/sickness pause. The first call after boot only
  // sets the level; later changes are edges (bedtime resets tonight's tuck-in,
  // wake arms the grumpy morning if bedtime was missed).
  void setNight(bool night);
  bool night()  const { return nightMode_; }
  bool tucked() const { return tucked_; }
  bool grumpy() const { return grumpyMs_ > 0; }

  // True when the giraffe is sleeping for the night (night + no recent action).
  bool nightSleeping() const;

  // Driven by main from the wall clock: true inside the school window. While at
  // school the world clock runs at 1/SCHOOL_SLOWDOWN speed. The window closing
  // also ends a call-home-early.
  void setSchool(bool inWindow);
  bool schoolWindow() const { return schoolWindow_; }

  bool sick() const { return sick_; }

private:
  void add(StatId s, uint8_t amount);   // clamp to 100 (no side effects)
  uint32_t decayInterval() const { return (uint32_t)((uint64_t)DECAY_INTERVAL_MS * 256 / rateQ8_); }
  uint32_t poopInterval() const { return (uint32_t)((uint64_t)POOP_INTERVAL_MS * 256 / rateQ8_); }
  void careHook();                      // shared by every care action: Excited window (+ recovery, later stories)
  void recover();                       // clear sick + both timers + the care counter
  void addWeight(int delta);            // clamp to WEIGHT_MIN..WEIGHT_MAX

  uint8_t  stats_[STAT_COUNT] = {100, 100, 100, 100};  // Hunger, Thirst, Fun, Hygiene
  uint32_t accum_     = 0;          // carried time toward next decay step
  uint32_t poopAccum_ = 0;          // carried time toward next poop spawn
  uint8_t  poop_      = 0;          // poop objects on screen, 0..MAX_POOP
  uint32_t sinceFeed_ = EXCITED_MS; // ms since last care action (drives Excited + Sleepy)
  uint32_t sinceRead_ = READING_MS; // ms since last read
  bool     nightMode_ = false;      // set by main; true during the night window
  bool     napMode_      = false;   // offline nap (clock unknown); not saved
  uint16_t rateQ8_       = 256;     // stage care rate (not saved; main sets it from the stage)
  bool     stageNap_     = false;   // a baby's/kid's daytime nap (not saved)
  bool     nightKnown_   = false;   // a first setNight() has set the level (later calls are edges)
  uint32_t nightElapsed_ = 0;       // real ms since bedtime without a tuck-in (not saved)
  uint32_t grumpyMs_     = 0;       // real awake ms of grumpy mood left (not saved)
  bool     schoolWindow_ = false;   // set by main; true inside the school window (not saved)
  bool     homeEarly_    = false;   // called home from school; clears when the window ends
  uint32_t schoolRem_    = 0;       // real ms carried toward the next 1/4-speed world ms

  // Saved care state (D8). Stored + round-tripped now; the rules that drive
  // them (weight, lasting sickness, grandma, bedtime) arrive in later stories.
  uint8_t  weight_        = WEIGHT_START;
  bool     sick_          = false;
  bool     away_          = false;
  bool     tucked_        = false;
  bool     missedBedtime_ = false;
  uint8_t  sickCares_     = 0;
  uint32_t zeroMs_        = 0;      // world ms with hunger or hygiene at 0 (sick onset)
  uint32_t sickMs_        = 0;      // world ms spent sick
};
