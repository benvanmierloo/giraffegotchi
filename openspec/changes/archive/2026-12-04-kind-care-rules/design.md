# Design: kind-care-rules

## Context

Today's code, which this design builds on (motivation is in proposal.md):

- **`src/pet.{h,cpp}`** is hardware-free and native-tested.
  - Needs decay with `DECAY_STEP` 1 per `DECAY_INTERVAL_MS` 60 s, for Hunger, Thirst and Fun only.
  - Hygiene drops only when a poop spawns: `POOP_INTERVAL_MS` 15 min, `POOP_SPAWN_PENALTY` 15. The penalty is skipped once `MAX_POOP` 4 is reached, so from full, Hygiene bottoms out at 40.
  - "Sick" is not a state: `sickTimer_ >= SICK_MS` (20 s) while Hunger or Hygiene is 0, and it clears the moment the need leaves 0.
  - Night is `setNight(bool)` plus a `NIGHT_WAKE_MS` (5 min) wake window after any care action. While `nightSleeping()`, `update()` returns early (no decay, poop or sickness).
- **`src/main.cpp`**:
  - `syncTime()` joins WiFi once at boot, *before* LVGL (the WiFi driver needs about 55 KB of heap), sets NTP via `configTzTime`, and turns WiFi off.
  - If the time can't be set (`s_timeSynced == false`), the device is daytime forever.
  - `updateDayNight()` runs every 60 s. It computes the night as sunset + 30 min → sunrise and calls `pet.setNight()`.
  - The loop calls `pet.update(now - lastTick)` every frame, except while `s_dead`.
  - The prank fast-mash `die()`/`revive()` uses `s_dead` and the `dead` pose.
  - The care buttons are FEED, DRINK, PLAY, CLEAN and BOOK (`ui::Btn`).
- **`src/io/save.{h,cpp}`**:
  - One NVS blob `"pet"`: `{magic 0x69, activeIdx, CareBlock sp[8]}`. Each `CareBlock` is `{hu, th, fn, hy, poop, dead}` (50 bytes in all).
  - On a magic or size mismatch it falls to `freshBlob()`, which resets every animal.
  - It writes only when a stat or poop changes (`markDirty`), throttled to ≤ once per 5 s.
  - Restore is as-is: inactive animals stay frozen.
- **Emotions → poses:** a switch in `src/render/sprite.cpp` (`emotionPose`) maps each emotion to a pose. The anim engine keys on `Emotion`.
- **Native tests:** `env:native` compiles only `pet.cpp` and `core/sky.cpp` (`build_src_filter`). `include/` is the project include dir, so it is on the path for every env.

## Goals / Non-Goals

**Goals:**
- Every rule in `specs/care-rules/spec.md` lives in hardware-free core code as named, tunable constants. `bun native` covers the core with a few new tests.
- `main.cpp` only feeds wall-clock facts (night? school? clock known?) into the core and draws placeholder state.
- One save bump (v1 → v2) carries every field this change needs, with an explicit migration.

**Non-Goals:**
- No styling. The context button and text labels are plain LVGL placeholders; candy-redesign restyles them.
- No rig mapping for the new states; pet-parts-rig does that.
- No reserved space in the care blob for other features. Each feature has its own versioned NVS slot (D8).

## Decisions

### D1. Constants (all tunable, in `Pet` / `care_config.h`)

| Rule | Constant | Value | Was |
|---|---|---|---|
| Need decay | `DECAY_INTERVAL_MS` (step 1) | 288 000 (4.8 min → 100 pts ≈ 8 h) | 60 000 |
| Poop | `POOP_INTERVAL_MS` | 4 200 000 (70 min) | 900 000 |
| Poop hygiene hit | `POOP_SPAWN_PENALTY` | 15, *also at the 4-poop cap* | 15, skipped at cap |
| Sick onset | `SICK_MS` | 7 200 000 (2 h world) | 20 000 |
| Recovery | `CURE_CARE_ACTIONS` | 2 | — |
| Grandma | `AWAY_AFTER_SICK_MS` | 86 400 000 (24 h world) | — |
| Come home | `HOME_MIN_NEED` | 50 | — |
| School slowdown | `SCHOOL_SLOWDOWN` | 4 | — |
| Meal | `MEAL_AMOUNT` | 100 (fills) | `FEED_AMOUNT` 25 |
| Snack | `SNACK_FUN` / `SNACK_HUNGER` / `SNACK_WEIGHT` | 15 / 10 / +2 | — |
| Play | `PLAY_AMOUNT` / `PLAY_WEIGHT` | 25 / −1 | 25 / — |
| Weight | `WEIGHT_MIN` / `WEIGHT_MAX` / `WEIGHT_START` | 10 / 40 / 20 | — |
| Drink, Clean | `DRINK_AMOUNT`, `CLEAN_AMOUNT` | 25, 40 (unchanged) | same |
| Bedtime grace | `TUCK_GRACE_MS` | 3 600 000 (60 min, real time) | — |
| Grumpy | `GRUMPY_MS` | 1 800 000 (30 min awake) | — |
| Catch-up cap | `CATCHUP_CAP_MS` | 14 400 000 (4 h world) | — |
| Catch-up floor | `CATCHUP_FLOOR` | 25 (one heart) | — |
| Offline nap | `NO_CLOCK_NAP_MS` | 7 200 000 (2 h untouched) | — |
| Catch-up message | `CATCHUP_MSG_MIN_MS` | 900 000 (15 min real gap) | — |
| Heartbeat save | `HEARTBEAT_SAVE_MS` | 300 000 (5 min) | — |
| Night wake window | `NIGHT_WAKE_MS` | 300 000 (unchanged) | same |

Hygiene on the 8 h scale: 7 poop ticks × 15 = 105, so 70 min × 7 = 8 h 10 min. Without the cap change, Hygiene could never reach 0 from full.

The poop tick keeps its name, "poop spawn". At the cap it is a spawn with no new poop.

### D2. One world clock inside `Pet::update`

`update(elapsedMs)` still takes real elapsed time and converts it to world time:
- **Away or night-sleeping (incl. the offline nap):** world time is 0.
- **School:** world time is `elapsed / 4`, with the remainder carried in a `schoolRem_` accumulator, so no milliseconds are lost.
- **Otherwise:** world time is `elapsed`.

Decay, poop, sick onset and time sick all consume world time. `sinceFeed_`, `sinceRead_`, the bedtime grace and the grumpy timer stay on real time.

*Alternative:* slow only the decay at school. Rejected: one clock is simpler to reason about and test, and it is kinder.

### D3. Presence and the new state

```
enum class Presence : uint8_t { Home, School, Grandma };
```
- **Presence:** Grandma wins. Otherwise School if `schoolWindow_ && !homeEarly_`. Otherwise Home.
- **New fields:** `sick_`, `zeroMs_` (onset), `sickMs_` (time sick), `sickCares_`, `away_`, `weight_`, `tucked_`, `nightElapsed_`, `missedBedtime_`, `grumpyMs_`, `homeEarly_`, `napMode_`.
- **New Emotion `Grumpy`.** Priority, highest first:
  1. Reading
  2. Excited
  3. Sleepy
  4. Sick
  5. Sad
  6. the lowest need emotion
  7. **Grumpy**
  8. Happy

  This makes it "slightly" grumpy: it never hides a real need.
- **Pose fallback:** `src/render/sprite.cpp` maps `Grumpy` → `"sad"` until pet-parts-rig gives it a real pose.

### D4. Actions (core API)

`meal()` replaces `feed()`. The other actions are `snack()`, `drink()`, `play()`, `clean()`, `medicine()`, `tuckIn()`, `callHome()` and `read()`.

- **A shared care hook.** Every care action (meal, snack, drink, play, clean, tuck-in) goes through it. The hook:
  - counts toward recovery while sick;
  - clears grumpy;
  - starts the Excited window (except tuck-in, which instead puts the pet to sleep: `sinceFeed_ = NIGHT_WAKE_MS`).
- **`medicine()`** cures when sick and is a no-op otherwise.
- **`callHome()`** has two cases:
  - **from Grandma:** each need becomes `max(v, 50)`; poop, sick, both timers and the poop accumulator are cleared; weight is untouched;
  - **from School:** sets `homeEarly_`, which clears when the school window ends.
- **Every action except `callHome()` is a no-op unless the pet is Home.** `main` also hides those buttons' effect.

Later changes (play-and-games: cuddle, bath) reuse the same care hook, so they count toward recovery automatically.

### D5. Schedule math is a separate pure module `src/core/care.{h,cpp}`

```
namespace care {
  struct Schedule { uint8_t schoolDays; uint16_t schoolStartMin, schoolEndMin,
                    bedtimeMin, wakeMin; uint8_t birthdayMonth, birthdayDay; };
  Schedule defaultSchedule();                 // built from care_config.h
  bool inSchool(const Schedule&, int wday, int minuteOfDay);   // wday 0=Sun
  bool inNight(const Schedule&, int minuteOfDay);              // bedtime..wake, wraps midnight
  uint32_t catchUpWorldMs(const Schedule&, int64_t lastSeenUtc, int64_t nowUtc, int tzOffsetMin);
}
```

`main` holds one `care::Schedule s_schedule = care::defaultSchedule()` and passes it everywhere. first-time-setup (its task 2.3) only overrides that value at runtime, so no signature changes later.

`main` calls `inSchool` and `inNight` from `updateDayNight()` (already once a minute) with `getLocalTime`. It then calls `pet.setSchool()` and `pet.setNight()`. The sunset + 30 rule is dropped for the pet, but the sky still uses the sunrise/sunset phases.

**`catchUpWorldMs`:**
- Walks the gap one minute at a time in local time (`utc + tzOffsetMin*60`; weekday = `(days + 4) % 7`).
- Each minute adds 0 at night, 15 s at school and 60 s otherwise.
- It stops as soon as `CATCHUP_CAP_MS` is reached, or after 14 days of minutes, at most 20 160 iterations, well under 10 ms.
- It returns 0 if `lastSeen` is 0 or before 2025-01-01, or if `lastSeen >= now`.
- A DST change inside the gap is off by up to an hour. That is acceptable under the cap.

*Alternative:* apply `min(gap, cap)` flat. Rejected: an overnight outage would then cost 2 hearts for a night the pet should have slept through.

`Pet::catchUp(worldMs)` runs decay and poop for `worldMs`, but never lowers a need below `CATCHUP_FLOOR`, and never touches the sick, away or grumpy state.

### D6. Bedtime and grumpiness

- When `setNight` goes false → true, `tucked_`, `nightElapsed_` and any stale `missedBedtime_` reset. So a flag left over from an outage can only affect the morning right after its own night.
- **The first night/day input after boot is not an edge.** It only sets the level, so a reboot at 23:00 keeps the restored `tucked_` and doesn't restart the grace. `nightElapsed_` is not saved: after a night-time reboot the grace counts again from the boot, which is kinder.
- `nightElapsed_` accumulates real time. At 60 min without `tucked_`, `missedBedtime_` is set.
- When night goes true → false and `missedBedtime_` is set, `grumpyMs_` arms for 30 min of real awake time, and `missedBedtime_` clears.
- The world is paused at night whether or not the pet is tucked in, as today, so forgetting only affects mood.
- **Lights out:** `main` dims the backlight to `BL_DIM` once, at the moment of tuck-in. A tap restores full brightness through the existing `wakeScreen()`, and the normal `DIM_AFTER_MS` idle dimming takes over again. The screen is not forced dim.
- **Bedtime anchor:** the configured schedule's bedtime and wake time. The compiled defaults are `CARE_BEDTIME_MIN` 20:00 and `CARE_WAKE_MIN` 07:00.
  - *Alternative:* keep the solar sunset + 30 rule. Rejected: at latitude 30° it starts bedtime around 17:45 in winter, too early for a 9-year-old, and she would be "forgetting" every evening.

### D7. Clock unknown

If `!s_timeSynced`:
- `setSchool(false)`, and no `setNight` (night stays false), so there is no grumpiness.
- `main` calls `pet.setNap(true)` once `now - s_lastInteract >= NO_CLOCK_NAP_MS`, and `setNap(false)` on any touch.
- The nap pauses the world like night, but has no bedtime bookkeeping.
- There is no catch-up, and last-seen is saved as 0 (unknown).

This avoids two failures:
- **Double-counting:** if a stale last-seen were kept, the next online boot would catch up hours the device actually ran.
- **An unkind offline night:** without the nap, an offline device never sleeps, so 2 h at 0 overnight could make the pet sick.

### D8. Save v2 (`src/io/save.cpp`)

```
struct CareBlockV2 {            // 12 bytes
  uint8_t  hu, th, fn, hy, poop;
  uint8_t  weight;
  uint8_t  flags;               // b0 sick, b1 away, b2 tucked, b3 missedBedtime/grumpy-pending
  uint8_t  sickCares;           // 0..2
  uint16_t zeroMin;             // sick-onset timer, minutes (<= 120)
  uint16_t sickMin;             // time sick, minutes (<= 1440)
};
struct PetSaveV2 { uint8_t magic /*0x6A*/; uint8_t activeIdx; uint8_t pad[2];
                   uint32_t lastSeenUtc /*0 = unknown*/; CareBlockV2 sp[8]; };   // 104 bytes
```

**One versioned NVS slot per feature.** The care blob keeps the existing `"pet"` key. Other features use their own keys and their own versions, and never bump the care blob's version:
- life-stages: `"life"`;
- play: `"play"`;
- grove: `"grove"`;
- device settings: their own key.

**Same key `"pet"`.** Restore reads `getBytesLength("pet")`, then dispatches:

| Stored | Action |
|---|---|
| 104 bytes and magic 0x6A | load as v2 |
| 50 bytes and magic 0x69 | migrate |
| anything else | `freshBlob()` |

Arduino `Preferences::getBytes` returns 0 when the stored blob is larger than the buffer, so read into a buffer of `max(sizeof v1, sizeof v2)`.

**Migration, per animal:**
- needs and poop are copied;
- weight = 20;
- sick, timers and bedtime flags = 0;
- `dead=1` → `away` flag;
- `lastSeenUtc = 0`.

The v2 blob is written immediately, so the migration runs once. Every step logs `[save] migrated v1→v2`.

**Timers** are stored in minutes, which is enough resolution for 2 h and 24 h rules. Decay and poop accumulators are not saved: a reboot forgives up to one step, which is kind.

**`Pet` gets `CareState state() const` / `void restore(const CareState&)`**, a POD that mirrors the block with clamping. `restore()` touches only the per-animal saved fields. The wall-clock inputs (`nightMode_`, `schoolWindow_`, `napMode_`, `homeEarly_`) are left alone, so they survive a species swap. `load(h,t,f,hy,poop)` stays as a thin wrapper for tests and the debug `'o'` key.

**Cadence:**
- The existing on-change write (≤ once per 5 s) stays.
- Sick, away, weight and flag changes also `markDirty()`.
- A heartbeat marks dirty every `HEARTBEAT_SAVE_MS` while the clock is known, so last-seen is ≤ 5 min stale.
- Slower decay means stats change about every 4.8 min instead of every minute, so total NVS writes go *down* compared with today.

**Last-seen** = `time(nullptr)` when synced, else 0.

**Catch-up at boot:**
- runs in `setup()` after `save::restore` and after the first `updateDayNight(true)`, so school and night flags are set;
- applies only to the active animal, and only when `presence() != Grandma`;
- always applies the caught-up `worldMs`, but shows the "I napped while you were gone!" label for 5 s only when the real gap is at least `CATCHUP_MSG_MIN_MS` (15 min). Last-seen can be up to 5 min stale, so an ordinary reset or reflash stays silent.

### D9. Remove the prank death

Delete `s_dead`, `die()`, `revive()`, `FAST_TAP_*` and the tap streak from `main.cpp`, along with every `if (s_dead)` branch.

The save drops `dead` (migrated as in D8). The `dead` pose art is left on LittleFS; parts-all-animals removes the sprite path.

*Alternative:* keep the gag as a "pretend nap". Rejected: the brief says "it never dies", and the gag punished eager tapping.

### D9b. If pet-parts-rig lands first (its design D14)

- **Grumpy:** add the Grumpy row (bored eyes + frown) to the rig's `expressionFor` emotion→parts table. Its switch is exhaustive and built with `-Werror=switch`, so `bun native` fails until the row exists.
- **Prank removal:** delete the rig's interim prank-death placeholder (`showSpecial(Frozen)`, the frozen Sad expression) together with `die()`/`revive()`.
- **Hiding the pet while away:** call `pet_view::setVisible(false)` (and `true` on return) instead of hiding `s_petImg`.

If kind-care-rules lands first, pet-parts-rig makes those substitutions itself.

### D10. Placeholder controls and state display

- **Context button:** `ui` gets one small labelled button in the upper-right of the scene, below the meters, plus a centred status label. `main` sets the button's label and its action each frame from core state:
  - **HOME:** shown at grandma's or at school; calls `callHome()`;
  - otherwise **MEDS** if sick;
  - otherwise **BED** at night before tuck-in;
  - otherwise **SNACK**.
- **Status label:** shows the school, grandma or napped message. All labels come from `tr()` (D13).
- **When the pet is not Home,** the pet image is hidden (`pet_view::setVisible(false)` if the rig is merged, D9b), foreground animations stop, and FEED, DRINK, PLAY, CLEAN and a BOOK tap return early. BOOK hold still opens the picker.
- candy-redesign replaces all of this with themed bubbles and a house icon. The core API stays the same.

### D11. Settings header `include/care_config.h`

Each setting is in `#ifndef` form, so a `-D` flag can override it:
- `CARE_SCHOOL_DAYS` (bitmask, Sun = bit 0; default Mon–Fri `0x3E`);
- `CARE_SCHOOL_START_MIN` 510 and `CARE_SCHOOL_END_MIN` 930;
- `CARE_BEDTIME_MIN` 1200 and `CARE_WAKE_MIN` 420;
- `CARE_BIRTHDAY_MONTH` / `CARE_BIRTHDAY_DAY` (placeholder values; the real date is set before gifting).

No core rule uses the birthday. candy-redesign reads it for decorations.

The header has no Arduino includes, so `env:native` compiles it.

### D13. Text table and `tr()` (`ui-text`)

```
// src/core/text.h  (hardware-free, native-tested)
enum class Lang : uint8_t { NL, EN };
enum class TextId : uint16_t { BtnFeed, BtnDrink, BtnPlay, BtnClean,
  MeterHunger, MeterThirst, MeterFun, MeterClean,
  CtxHome, CtxMeds, CtxBed, CtxSnack,
  MsgSchool, MsgGrandma, MsgNapped,
  PickChoose, PickBack, PickMore, PickSwapping, Count };
const char* tr(TextId id);       // current language; empty/missing NL -> EN
void setLanguage(Lang l);        // runtime override (first-time-setup will persist it)
Lang language();                 // starts at UI_DEFAULT_LANG
```

- **The table** is one `static const struct { const char* en; const char* nl; } kText[]`, indexed by `TextId`. A `static_assert` checks that its size equals `TextId::Count`.
- **The default language** is `UI_DEFAULT_LANG` (default `Lang::NL`), in `#ifndef` form in `include/care_config.h`. This change doesn't persist the language. first-time-setup adds the choice and stores it, then calls `setLanguage()` at boot.
- **Relabelling:** `ui::relabel()` re-applies `tr()` to every table-backed label (buttons, meters, context button, status label, picker). Call it after `setLanguage()`.
- **Diacritic decision:** today's fonts are built-in Montserrat 12/14, which cover ASCII 0x20–0x7E only, and `LV_USE_FONT_PLACEHOLDER` is 0. So a missing glyph is silently dropped: "Tot na school!" is safe, but "café" would show "caf".
  - Every text in this change is ASCII-only Dutch.
  - A native test asserts that every table byte is < 0x80, so the check isn't left to memory.
  - candy-redesign, which adds a font with the Latin-1 range (é ë è ï ö ü), relaxes that test.
  - *Alternative:* accept a placeholder box. Rejected: the box is off in `lv_conf.h`, and it would look broken to a 9-year-old.
- **Animal display names** (`Species::displayName`) are proper names and stay out of the table.

| Id | EN | NL |
|---|---|---|
| BtnFeed / BtnDrink / BtnPlay / BtnClean | FEED / DRINK / PLAY / CLEAN | ETEN / DRINK / SPELEN / WASSEN |
| Meter letters | H / T / F / C | H / D / P / S (honger, dorst, plezier, schoon) |
| CtxHome / CtxMeds / CtxBed / CtxSnack | HOME / MEDS / BED / SNACK | THUIS / PIL / BEDJE / SNOEP |
| MsgSchool | See you after school! | Tot na school! |
| MsgGrandma | At grandma's! Tap HOME | Bij oma! Tik op THUIS |
| MsgNapped | I napped while you were gone! | Ik heb een dutje gedaan! |
| PickChoose / PickBack / PickMore / PickSwapping | choose animal / back / more / swapping... | kies een dier / terug / meer / wisselen... |

### D12. Inactive animals and swaps

These stay unchanged: `applySpeciesSwap` captures and loads the per-species block. Only the active `Pet` gets `update()` and catch-up.

School and night are global (wall clock), so they apply to whichever animal is active. Grandma is per animal: swapping away from an animal at grandma's leaves it there.

## Risks / Trade-offs

- **[Rules take hours to see on the device]** → `DEBUG_KEYS` gets new keys:
  - `F` = +1 h world time;
  - `N` / `S` = force night / school;
  - `K` = simulate an 8 h catch-up.
- **["A day sick" is 24 h of world time, so ~1.5–2 real days with nights paused]** → Kinder, and it matches "paused asleep at night". If the user wants 24 wall-clock hours, change it to real time in one place (D2).
- **[Hidden pet at school on holidays]** → HOME brings it back for the rest of the window. There is no holiday calendar (compiled-in settings only).
- **[Weight has no consequence yet]** → Intentional (no punishment). hatch-and-grow's personality ("foodie" / "sporty") and candy-redesign's display give it meaning.
- **[Grumpy uses the sad pose until the rig maps it]** → Acceptable placeholder. It is the lowest-priority mood.
- **[Fixed bedtime ignores weekends]** → One compiled bedtime for now. A settings page is a later change.
- **[DST or timezone change during an outage]** → ≤ 1 h error, inside the 4 h cap and the floor.
- **[Rollback to v1 firmware]** → v1 sees a 104-byte blob, `getBytes` fails, and it starts fresh. No boot loop, but stats reset. Acceptable for a dev rollback.

## Migration Plan

1. Flash v2 over a device holding a v1 save. Serial shows `[save] migrated v1→v2`, and each animal keeps its needs and poop.
2. A prank-dead animal boots at grandma's.
3. **Rollback:** reflash the previous firmware. Its save resets to fresh (see Risks).
