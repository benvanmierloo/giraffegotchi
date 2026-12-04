# Tasks

Each numbered group is one story: implement it, run `bun native`, `bun upload`, verify on the device, then commit. No `data/` changes, so `bun flash` is not needed.

## 1. Settings header + schedule math (core only)

- [x] 1.1 Add `include/care_config.h` with the D11 settings, each in `#ifndef` form: school days bitmask, school start/end, bedtime/wake, birthday month/day. Use no Arduino includes. Verify that `bun native` and `bun compile` both see it.
- [x] 1.2 Add `src/core/care.{h,cpp}` per design D5:
  - a `Schedule` struct and `defaultSchedule()`, built from `care_config.h`;
  - `inSchool(sched, wday, minute)`, `inNight(sched, minute)` (wraps midnight) and `catchUpWorldMs(sched, lastSeen, now, tzOffsetMin)`;
  - `main` keeps one `s_schedule` and passes it to every call.
  - `catchUpWorldMs` walks the gap minute by minute: night counts 0, school counts 1/4, other time counts 1. It stops at `CATCHUP_CAP_MS` or after 14 days.
  - It returns 0 for an unknown (0), pre-2025 or future last-seen.
  - Add `+<core/care.cpp>` to `env:native` `build_src_filter` in `platformio.ini`. Verify that `bun native` builds.
- [x] 1.3 Add a small `test/test_care/test_care.cpp` with 3 tests:
  - the school window edges, Fri 15:29 in and Sat 10:00 out;
  - an overnight 21:00 → 07:30 gap gives about 30 min;
  - a 2-day gap caps at 4 h and a future last-seen gives 0.

  Verify that `bun native` passes.

## 1b. Text table (NL default, EN fallback)

- [x] 1b.1 Add hardware-free `src/core/text.{h,cpp}` per design D13: the `Lang` and `TextId` enums, the EN/NL table with every row from the D13 table, `tr()` with the EN fallback, `setLanguage()` / `language()`, and a `static_assert` on the table size. Add `UI_DEFAULT_LANG` (default NL) to `include/care_config.h`, and `+<core/text.cpp>` to `env:native` in `platformio.ini`. Verify that `bun native` builds.
- [x] 1b.2 Add a small `test/test_text/test_text.cpp` with 3 tests:
  - the default language is NL;
  - an empty NL text falls back to EN;
  - every table byte is ASCII (< 0x80), until candy-redesign's font lands.

  Verify that `bun native` passes.
- [x] 1b.3 Switch the existing labels to `tr()`: `BTN_LABEL` and `METER_LABEL` in `src/ui.cpp`, and the picker's "choose animal" / "back" / "more" / "swapping..." in `src/main.cpp` `buildPicker()`. Add `ui::relabel()`, and add a `DEBUG_KEYS` `L` key that toggles the language and calls it. Verify on the device: the buttons read ETEN/DRINK/SPELEN/WASSEN by default, `L` switches them to English, and no letters are missing. _(serial/sim-verified; on-device visual/touch check pending)_

## 2. Save v2 + migration (all new fields at once)

- [x] 2.1 In `src/pet.{h,cpp}`, add the `CareState` POD (needs, poop, weight, sick, away, tucked, missedBedtime, sickCares, zeroMin, sickMin). Add `Pet::state()` / `Pet::restore(const CareState&)` with clamping, and keep `load(...)` as a wrapper. Verify that the existing `test_load_*` tests pass in `bun native`.
- [x] 2.2 Rewrite `src/io/save.{h,cpp}` to the D8 layout:
  - `CareBlockV2` and `PetSaveV2`, magic 0x6A, 104 bytes, with a `lastSeenUtc` field;
  - restore dispatches on `getBytesLength("pet")` plus the magic;
  - migrate v1 (50 bytes, 0x69): copy needs and poop, weight 20, `dead` → away flag, last-seen 0;
  - write v2 immediately and log `[save] migrated v1→v2`.

  Keep the `captureActive` / `loadActive` / `writeNow` / `tick` signatures, minus the `dead` argument.
- [x] 2.3 Verify on the device: flash over the current v1 save, and check that serial shows the migration and each animal's saved needs and poop. Reboot and check that `[save]` shows the v2 load with the same values.

## 3. Slow needs + poop that counts at the cap

- [x] 3.1 In `src/pet.h`, set `DECAY_INTERVAL_MS` to 288000 and `POOP_INTERVAL_MS` to 4200000. In `Pet::update` (`src/pet.cpp`), apply `POOP_SPAWN_PENALTY` on every poop tick, also at `MAX_POOP`. Add an `F` key (+1 h world time) to the `DEBUG_KEYS` block in `src/main.cpp`.
- [x] 3.2 Update `test/test_pet/test_pet.cpp` for the cap change, and add one test: a full Hygiene with no cleaning reaches 0 after 7 poop ticks. Verify with `bun native`.
- [x] 3.3 Verify on the device: meters barely move over 10 minutes. With `DEBUG_KEYS`, pressing `F` 8 times empties Hunger, Thirst and Fun. _(serial-verified; on-device visual/touch check pending)_

## 4. Meal, snack, weight + context button scaffold

- [x] 4.1 In the core, rename `feed()` → `meal()` (Hunger → 100) and add `snack()` (+15 Fun, +10 Hunger, +2 weight). `play()` now burns 1 weight. Add weight with range 10..40 and start 20, plus a shared care hook (Excited window, later the sick-cure counter and grumpy clear). Update the hard-coded 65/74 expectations in `test/test_pet/test_pet.cpp`, and add one snack/play weight test with clamping. Verify with `bun native`.
- [x] 4.2 In `src/ui.{h,cpp}`, add the placeholder context button and the centred status label (D10), wired in `src/main.cpp`. Every label comes from `tr()` (`CtxSnack` etc.); start with SNACK → `pet.snack()` and the eat animation. FEED calls `pet.meal()`. Verify on the device: SNACK raises Fun and serial logs the weight; FEED fills the Hunger meter. _(serial-verified; on-device visual/touch check pending)_

## 5. Sickness that lasts + medicine

- [x] 5.1 In the core, latch `sick_` after `SICK_MS` (2 h world) with Hunger or Hygiene at 0.
  - Cure it with `medicine()` or with 2 care actions through the care hook. Recovery resets both timers.
  - `emotion()` returns Sick while it is latched.
  - Update `test_emotion_sick_from_*`, and add one test: sick → one meal still sick → a second care action cures.

  Verify with `bun native`.
- [x] 5.2 In `src/main.cpp`, the context button shows MEDS while sick and calls `pet.medicine()`. Every sick or weight change calls `save::markDirty()`. Verify on the device: use `F` until sick, reboot and check it is still sick (timer saved), then MEDS cures it. _(serial-verified; on-device visual/touch check pending)_

## 6. Grandma instead of death (remove the prank)

- [x] 6.1 In the core:
  - after `AWAY_AFTER_SICK_MS` (24 h world) sick → Grandma presence, with the world clock paused;
  - `callHome()` from Grandma: each need `max(v,50)`, poop 0, sick and timers cleared, weight kept;
  - care actions are no-ops while not Home.

  Add one test: a day sick → Grandma, then callHome → 50/50/70/50 with poop 0 and weight unchanged. Verify with `bun native`.
- [x] 6.2 In `src/main.cpp`: _(serial-verified; on-device visual/touch check pending)_
  - remove `s_dead`, `die()`, `revive()`, `FAST_TAP_*` and the tap streak, plus every dead branch (loop, `applySpeciesSwap`, setup, `onButton`);
  - when not Home, hide the pet image, stop the foreground anims and ignore FEED/DRINK/PLAY/CLEAN/BOOK-tap; BOOK hold still opens the picker;
  - the context button shows HOME, and the status label says the pet is at grandma's.

  Verify on the device: six fast taps no longer kill. `F` × 26 from empty → the pet goes to grandma's. HOME brings it back at half needs. A v1-saved dead animal boots at grandma's.
- [x] 6.3 *Only if pet-parts-rig is already merged* (its design D14): _(n/a: pet-parts-rig landed after this change; per design D14 it handles the frozen-sad removal and setVisible)_
  - delete the rig's frozen-sad prank-death placeholder (`showSpecial(Frozen)` and its Engine priority slot) along with `die()`/`revive()`;
  - hide and show the pet while away with `pet_view::setVisible(false/true)` instead of hiding `s_petImg`.

  Verify on the device: going to grandma's hides the panda rig, and HOME shows it again.

## 7. School mode

- [x] 7.1 In the core:
  - add `setSchool(bool)` and the 1/4 world clock with a remainder carry;
  - School presence unless `homeEarly_`; `callHome()` from School sets `homeEarly_`, and it clears when the window ends.

  Add one test: 4 h at school decays like 1 h. Verify with `bun native`.
- [x] 7.2 In `src/main.cpp`, `updateDayNight()` calls `care::inSchool()` with the local weekday and minute, then `pet.setSchool()`. The status label says "see you after school!". Add a `DEBUG_KEYS` `S` key that forces school. Verify on the device with `S`: the pet is hidden, the label shows, and HOME brings it back. If possible, also verify for real on a weekday at 08:30. _(serial-verified with `D`+`S`; on-device visual/touch check and a real weekday 08:30 pending)_

## 8. Bedtime, lights out, grumpy morning

- [x] 8.1 In the core:
  - add `tuckIn()`: night only; sleeps at once; counts as care;
  - track the bedtime grace on real time: no tuck-in within 60 min sets missedBedtime;
  - the first night/day input after boot sets the level only, not an edge; a night start clears a stale missedBedtime;
  - on night → day, arm `GRUMPY_MS` (30 min); any care action clears it;
  - add `Emotion::Grumpy` at the priority from D3.

  Add one test: night without tuck-in for 60 min → grumpy after wake; a play clears it. Verify with `bun native`.
- [x] 8.2 Wiring: _(serial-verified with `N`/`D`/`F`/`b` and a reboot; on-device visual/touch check of the BED tap, the dim and the sad pose pending)_
  - in `src/main.cpp`, `updateDayNight()` uses `care::inNight()` (`s_schedule` bedtime/wake) for `pet.setNight()` instead of sunset + 30;
  - the context button shows BED at night until the pet is tucked in;
  - on tuck-in, dim the backlight to `BL_DIM` once; a tap re-brightens it through `wakeScreen()`;
  - add a `DEBUG_KEYS` `N` key that forces night;
  - in `src/render/sprite.cpp` `emotionPose`, map `Grumpy` → `"sad"`.

  Verify on the device: at 20:00 (or with `N`), BED dims the screen. After a tuck-in, a reboot keeps it tucked in. Leaving it untucked for an hour shows the sad/grumpy pose after wake, and a care action clears it.
- [x] 8.3 *Only if pet-parts-rig is already merged:* _(n/a: pet-parts-rig landed after this change; per design D9b/D14 it adds the Grumpy row to `expressionFor` itself)_ add the `Grumpy` row (bored eyes + frown, 1 px sag, slower blink) to the rig's `expressionFor` table (pet-parts-rig D6/D14). Verify that `bun native` builds (exhaustive switch) and that the grumpy panda shows on the device.

## 9. Boot catch-up, clock-unknown fallback, heartbeat

- [x] 9.1 Add `Pet::catchUp(worldMs)`: decay and poop with a floor of 25, no sick, away or grumpy changes. Add one test: Hunger 30 plus a 4 h catch-up → 25 and not sick. Verify with `bun native`.
- [x] 9.2 In `src/main.cpp` `setup()`, after `save::restore` and `updateDayNight(true)`:
  - if the time is synced and the pet is not at grandma's, call `care::catchUpWorldMs(lastSeen, time(nullptr), tzOffsetMinutes())`, then `pet.catchUp()`;
  - show "I napped while you were gone!" for 5 s only if the real gap is at least `CATCHUP_MSG_MIN_MS` (15 min).

  Save `lastSeenUtc` = `time(nullptr)` when synced and 0 otherwise, and mark dirty every `HEARTBEAT_SAVE_MS` (5 min). Add a `DEBUG_KEYS` `K` key that simulates an 8 h catch-up. _(serial-verified: boot catch-up, `K` → 2 h 56 min world with the 25 floor, heartbeat write at ~5 min; on-device visual check of the message pending)_
- [x] 9.3 Clock-unknown fallback: _(serial-verified: a 17 min reset-held gap at night → world 0 + napped message; `-DDEBUG_OFFLINE` boot → no catch-up, last-seen 0, nap; next online boot → no catch-up. A 1 h daytime power pull and touch-to-wake pending)_ when `!s_timeSynced`, there is no school, bedtime or catch-up. Call `pet.setNap(true)` after 2 h with no touch, and `setNap(false)` on the next touch (`touchRead`). Verify on the device:
  - pull power for about 1 h in the daytime, and on reboot the label shows and the needs drop slightly but not below 25;
  - boot with WiFi off and check on serial that there is no catch-up.

## 10. Docs + integration check

- [x] 10.1 Update `CLAUDE.md` (save magic 0x6A v2; the care rules summary; no prank death; the new test count) and the `bun native` count in the `package.json` `help` string. Verify that `bun native` reports the count the docs state.
- [x] 10.2 Integration soak on the device: let it run for a school day with the real clock. Check on serial `[save]` that last-seen keeps updating, then do a full species swap round-trip: the inactive animals stay frozen and each keeps its own weight and sick/away state. _(serial-verified with a 335 s soak at night: heartbeat `[save] write` with a fresh last-seen, a full 6-animal swap round-trip with each keeping its own needs/weight; the real school-day soak is pending)_
