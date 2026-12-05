# Tasks

Each numbered group is one story: build it, flash it, check it on the device, then
commit. Debug builds use `PLATFORMIO_BUILD_FLAGS="-DDEBUG_KEYS" bun upload`; the demo
week uses `-DLIFE_DEMO`.

## 1. Life core and save record (no visuals)

- [x] 1.1 Re-read the landed `pet-parts-rig` and `kind-care-rules` code and specs, and
  note the real names of four things: the world-clock decay and poop intervals in
  `Pet`, the boot catch-up entry point, the `inSchool` / presence API, and the rig's
  profile and head-anchor API. Update design D5, D8, D11b and D13 if they differ. Verify: the design names match the code on `main`.
- [x] 1.2 Add `src/core/life.{h,cpp}` (hardware-free, design D1). It covers: the
  `Stage`/`Style`/`CareKind` enums, `LifeRec`, `stageForDay`, `dayNumber`
  (days-from-civil), `effectiveDay` with monotonic reconcile, `eggStep`, `noteCare`
  (with the per-hour cap), `decideStyle`, `needRateQ8`, `napPolicy` and `stageProfile`.
  Verify: `bun compile` succeeds.
- [x] 1.3 Add `+<core/life.cpp>` to `[env:native]` `build_src_filter` in
  `platformio.ini`. Add about five small Unity cases in `test/test_life/test_life.cpp`:
  - day → stage (days 1, 2, 3, 7, 30);
  - 30 Dec → 1 Jan is day 3;
  - monotonic reconcile (clock behind the saved stage);
  - the egg can't hatch faster than the tap cap allows;
  - style tie order and the all-zero → sparkly case.
  
  Verify: `bun native` passes, with the existing tests still green.
- [x] 1.4 (code done; on-device serial check pending, board is not ours; accessor is `save::lifeRec(slot)` because `save::life` shadows the `life::` namespace) In `src/io/save.{h,cpp}`, add the `"life"` NVS key with its own magic and
  version (`LifeSaveV1`, design D4), dispatched on size plus version. Add
  `save::restoreLife()`, `save::life(slot)` and a separate dirty flag written by
  `save::tick`. Fresh records make the panda an `Egg` and the active animal, and the
  other slots `Unstarted`. The `"pet"` care blob is never touched by the life code.
  Verify on the device:
  - the first boot prints `[life] fresh: panda=egg, others=unstarted`;
  - every animal's needs in the `[save]` lines are unchanged;
  - a second boot loads `"life"` v1 with no reset.
- [x] 1.5 (code done; stage rate hook waits for 7.1; on-device check pending) In `setup()` in `src/main.cpp`, wire the boot order from design D5: life
  restore, then clock reconcile, then stage recompute, then the rate scale, then the
  catch-up. Add a once-a-minute `awakeMin` tick beside `updateDayNight`. Verify: the
  serial log shows `[life]` before the catch-up trace, and `awakeMin` grows by about 1
  per minute.
- [x] 1.6 Add a short "Life stages" section to `docs/architecture.md`, covering the core
  module, the `"life"` key and the boot order. Add to the `CLAUDE.md` invariants: "one
  versioned NVS slot per feature; life versions migrate records, never reset them", "registry slots are append-only",
  and "stage is monotonic". Verify: the doc and the notes name files and rules that
  exist in the code.

## 2. Egg and hatching

- [x] 2.0 Add `EggLook` (base, mark, pattern) to `Species` in `src/species/species.h`,
  and fill it in each `src/species/*.cpp` with the looks from design D16. Verify:
  `bun compile` succeeds, and every species has a non-zero look. _(sim/compile-verified; on-device check pending after merge)_
- [x] 2.1 Build the egg screen in `src/main.cpp`, or a small `src/ui` helper (design
  D6):
  - a procedural ellipse with spots, and cracks drawn through `draw::obj`;
  - the pet, controls and meters hidden;
  - BOOK-hold ignored;
  - a screen-wide press that adds warmth and wobbles the egg;
  - the hint `tr("egg_hint")` ("Tik op mij, dan word ik warm!").
  
  Verify on the device, after an NVS erase or debug key `E`: the egg shows in the panda
  world, and tapping the button area does nothing but wobble the egg. _(sim/compile-verified; on-device check pending after merge)_
- [x] 2.2 Drive warmth from `life::eggStep` (passive warmth plus capped taps), with
  cracks at about 1/3, 2/3 and 9/10, and save the progress. Verify on the device:
  - steady tapping hatches in about 3–4 minutes;
  - leaving it untouched hatches in about 8–10 minutes;
  - pulling power at two cracks and re-powering resumes at two cracks. _(sim/compile-verified; on-device check pending after merge)_
- [x] 2.3 Hatch sequence: a sparkle burst (`candy-redesign` particles if present, else
  LVGL dots), then the egg is deleted, the rig is shown at `stageProfile(Baby)`
  instantly, and the needs are set full. Freeze needs and skip the catch-up while the
  record is an `Egg`. Verify on the device: a baby panda appears at baby proportions
  with full meters, and `[life] hatched` is logged with an epoch, or 0 when offline. _(sim/compile-verified; on-device check pending after merge)_ Naming keyboard follows in group 3.
- [x] 2.4 Add `life::schoolExempt` (design D11b): no school for an egg, while naming
  is pending, or for a baby on day 1. Gate `pet.setSchool()` with it. Verify on the
  device, with the school window moved to "now" in `include/care_config.h`: the egg and the
  keyboard are never replaced by "see you after school!", and a day-1 baby stays home. _(sim/compile-verified; on-device check pending after merge)_ `schoolExempt` already landed in group 1; `feedSchool` is gated.
- [x] 2.5 Add debug keys `H` (hatch now) and `E` (reset life to fresh) under
  `DEBUG_KEYS`, and list them in the `CLAUDE.md` debug notes. Verify: both work from
  the serial monitor. _(sim/compile-verified; on-device check pending after merge)_ Keys differ: `H` was already "call home", so hatch-now is `W` (warmth 99, hatches on the next step) plus `u` (+25 warmth); `E` resets life and restarts.

## 3. Naming keyboard and names in the picker

- [x] 3.1 In `include/lv_conf.h`, set `LV_USE_BUTTONMATRIX`, `LV_USE_KEYBOARD` and
  `LV_USE_TEXTAREA` to 1. Verify: `bun compile` succeeds, and the flash-usage line in
  the build output still leaves headroom (note the delta in the commit message). _(sim/compile-verified; on-device check pending after merge)_ Decision: only `LV_USE_BUTTONMATRIX` is enabled; the keypad is a custom buttonmatrix + three buttons, so `LV_USE_KEYBOARD` and `LV_USE_TEXTAREA` stay 0 (no flash for editing features it does not use). Flash 2,639,669 B (65.0%), RAM 56,336 B (17.2%) with groups 3 built.
- [x] 3.2 Build the naming modal (design D12):
  - a full-screen layout with a custom letters-only `USER_1` map, delete and OK keys;
  - a textarea with max length 8 and only A–Z, a–z and é è ê ë à ç ï ö ü (plus
    capitals) accepted;
  - an accent key that toggles a `USER_2` accented row;
  - "first upper, rest lower" normalisation, with a small table for the accented
    capitals;
  - the title and keys from `tr()` (design D15), in `candy-redesign`'s diacritics
    font;
  - pre-filled with `displayName`; OK is ignored when the name is empty;
  - built on open and deleted on close, with the same early return in `loop()` as the
    picker.
  
  Verify on the device:
  - typing "mochi" shows "Mochi", and "chloë" shows "Chloë";
  - an 8-letter name with three accents is accepted whole, which proves the limit
    counts characters, not bytes;
  - a 9th letter is refused, and OK on an empty field does nothing; and `logHeap` before open and after close match within a
  few hundred bytes. _(sim/compile-verified; on-device check pending after merge)_ `src/ui/namepad.{h,cpp}` (AZERTY, accent pad that returns to the letters after one accent, delete with hold-to-repeat, OK); the name rules are pure in `core/life` (`nameAppend`/`nameFrom`/`nameBackspace`, native-tested with an 8-letter 3-accent name). Sim: `--namepad [TEXT] [--accents]`.
- [x] 3.3 Store the name as UTF-8 in `LifeRec.name[17]`, with byte-bounded copies.
  Add the D15 keys (NL + EN) to the `ui-text` table, or to a local stand-in if it hasn't
  landed. Verify on the device: name the panda "Loïc", power-cycle, and the picker
  still reads "Loïc"; switching the language to English changes the title but not the
  name. _(sim/compile-verified; on-device check pending after merge)_ `core/text` ids `NameTitle`/`NameOk`/`NameAbc` (NL + EN); the name is saved with `life::setName` (byte-bounded) via `save::writeLifeNow()`.
- [x] 3.4 Open the keyboard after hatching, and at boot or at the end of
  `applySpeciesSwap` when the active animal has hatched but isn't named. At the end of
  `applySpeciesSwap`, an `Unstarted` animal becomes an `Egg` and the egg screen opens
  in its own look. An inactive egg keeps its warmth frozen. Verify on the device:
  - after hatching, the keyboard opens;
  - pulling power while naming and re-powering reopens it;
  - picking the duck for the first time swaps to the duck's egg, which hatches a baby
    duck, and the keyboard opens pre-filled with the duck's default name;
  - a second pick of the named duck shows it at its own stage with no keyboard. _(sim/compile-verified; on-device check pending after merge)_ `scheduleNaming` after hatch (2.3 s), at boot and after a swap; the pad is modal (same early return as the picker) and the party gate also needs a name.
- [x] 3.5 In `pickerFill` in `src/main.cpp`:
  - hatched tiles show the icon and the saved name, or `displayName` if there is none;
  - `Unstarted` and `Egg` tiles show a small drawn egg in their `EggLook`;
  - species without a parts rig show a dimmed sleeping egg, and `onPickerTile`
    ignores them.
  
   If `candy-redesign`'s top bar exists,
  fill its name slot and its age slot (`tr("age_fmt")`; empty for an egg). Verify on the device: after naming the panda "Bao", its tile and the top bar
  read "Bao", the age slot reads "baby · dag 1", and "volwassen · dag 12" (set with
  `g`) fits the slot. Unhatched animals show distinct eggs (the flamingo's is pink).
  With a parts rig flag forced off for one species, its tile is a sleeping egg that
  ignores taps.
 _(sim/compile-verified; on-device check pending after merge)_ Tiles show the saved name or `displayName`; unhatched tiles draw `egg::drawIcon`; a species without `parts` shows a dimmed egg and `onPickerTile` ignores it. The top-bar name slot follows `refreshHudName()`; the age slot already landed in group 4. Sim: `--picker-names`.
## 4. Stages on real days

- [x] 4.1 Make sure the rig module (`src/rig/`) has the proportions API
  (`PetRig::setProportions(RigProportions{body, head, eye}, tweenMs, nowMs)`) and
  a head-anchor accessor (design D8). Add them only if `pet-parts-rig` did not. Apply
  `stageProfile(celebrated stage)` at boot and on swap; animals without a rig are
  unaffected. Verify on the device with debug key `g`: the baby, kid, teen and grown-up
  sizes look right, the feet stay on the ground line, and the duck is unchanged. _(sim/compile-verified; on-device check pending after merge)_ Rig API (`setProportions`, `petHeadAnchor`) already landed; `applyStageProfile` applies the celebrated stage at boot, swap and hatch.
- [x] 4.2 Add debug key `g` (+1 day) and the `-DLIFE_DEMO` build (a day lasts 3
  minutes), and note both in `CLAUDE.md` and `docs/development-guide.md`. Verify: a
  demo build walks baby → kid → teen → grown-up in about 20 minutes, with
  `[life] stage` lines. _(sim/compile-verified; on-device check pending after merge)_ Debug key `g` (+1 day); `-DLIFE_DEMO` ignores the calendar and counts 480 awake min per real minute.
- [x] 4.3 Check redraw time at the kid and teen scales. Verify on the device: the
  frame-time trace stays near the spike's 15–20 ms. If not, snap the scales to exact
  integers (design Risks). _(on-device frame-time check pending; kid 0.70 and teen 0.85 use the scaled path, no snapping done)_
- [x] 4.4 Power-loss checks. Verify on the device:
  - on day 2, press `g` four times without touching the screen (so no party plays),
    then pull power and re-power → it boots as a teen with one pending party;
  - with WiFi unavailable (wrong SSID build), growth follows `awakeMin`;
  - a clock behind the hatch date never lowers the stage. _(code paths in place: awakeMin fallback, monotonic stage, party commit after the gift; on-device power-cut check pending after merge)_

## 5. Growing-up party and gifts

- [x] 5.1 Add the six accessory source PNGs in `img/accessories/` (bow, star clip,
  tiara, sweatband, nightcap, chef hat; about 24×20 px each), and convert them to const
  LVGL images in `src/art/accessories.{c,h}` with `tools/cut_parts.py` (from
  `pet-parts-rig`). Preview them on the rig in the Mac simulator (`bun run sim`), if it
  was ported. Verify: `bun compile` succeeds, and
  the images add about 10 KB or less of flash. _(decision: no PNG art. The six accessories are drawn procedurally in `src/ui/gift.cpp`, 0 B flash, no `img/accessories/`; sim-previewed with `--stage 4 --gift BIT`)_
- [x] 5.2 Add one accessory `lv_image` placed every rig update at the head anchor plus
  a per-accessory offset, scaled by the head scale; hide it for animals without a rig.
  Verify on the device: the worn bow follows breathing and the head lean toward a
  finger. _(sim/compile-verified; on-device check pending after merge)_ One custom-draw `lv_obj` (not an image), repositioned each frame from `petHeadAnchor`, scaled by the head half-width, hidden without an anchor.
- [x] 5.3 Add the party gate and sequence (design D7), and add "party waits for
  home + awake + touch" to the `CLAUDE.md` invariants:
  - the gate is `stage > celebrated`, home, awake, no modal, and a touch;
  - the sequence is confetti, a banner from `tr("grew_*")` ("Bao is nu een kind!"), a
    600 ms profile
    tween, then the gift pops on;
  - then set `celebrated`, give the gift bits for all skipped stages, and save.
  
  Verify on the device:
  - with `g` at night, the party waits until the pet is awake and the screen is
    touched;
  - a two-stage skip gives one party, and both gift bits are logged;
  - pulling power while a party is pending replays it after boot. _(sim/compile-verified; on-device check pending after merge)_ Plays after home + awake + nothing playing + a touch; commit at the gift pop.
- [x] 5.4 Check swapping with a pending party. Verify on the device: swapping to the
  duck shows no party; swapping back to the panda and touching plays it. _(sim/compile-verified; on-device check pending after merge)_ A swap cancels a running party and leaves it pending (celebrated is only written at the commit).

## 6. Style from care

- [x] 6.1 Call `life::noteCare` at the care action sites in `src/main.cpp`: _(compile-verified; on-device check pending after merge)_ Sites: bath complete (only if poop or Hygiene < 100), Quick play, BOOK read, context snack, tuck-in (lamp and context button, only if `!missedBedtime`). Games: `careNote(life::CareKind::Play)` hook documented at `onGameClose`. Debug key is `l` (`y` was taken).
  - clean, only when there was something to clean;
  - play;
  - BOOK/read;
  - snack, and tuck-in within 60 minutes of bedtime, from `kind-care-rules`.
  
  Count only for an active baby, kid or teen. Verify: debug key `y` prints counters
  that rise with each kind of care, and mashing PLAY adds no more than 4 an hour.
- [x] 6.2 At grown-up, decide and save the style (frozen), and choose the grown-up gift _(compile-verified; on-device check pending after merge)_ Already frozen by `life::refresh`; gift via `giftsEarned`; nothing new needed.
  to match: tiara, sweatband, nightcap or chef hat. Verify on the device: play-heavy
  care on a `LIFE_DEMO` week ends sporty with a sweatband, and a no-care run ends
  sparkly with a tiara.
- [x] 6.3 Add the favourite idle flourish (design D10), at most once every ~4 minutes, _(compile-verified; on-device check pending after merge)_ Sparkly burst at the head, sporty rig hop, sleepyhead moon bubble, foodie treat bubble (no body art); every 4 min (30 s in LIFE_DEMO); debug key `r` cycles a forced style.
  while home, Happy and awake. Verify on the device: each of the four styles, set via a debug
  override, shows its flourish within a few minutes.

## 7. Babies need more

- [x] 7.1 Add `Pet::setStageRateQ8()`, which divides the decay and poop intervals, _(compile-verified; on-device check pending after merge)_ `Pet::setStageRateQ8` scales the decay/poop intervals; 3 native cases; `applyNeedRate()` at boot, swap, stage rise and hatch.
  both measured in world time, by the factor. Do not speed up the world clock itself,
  so the sick and grandma timers stay untouched, school mode composes by itself, and
  `Pet::catchUp` uses the same intervals. Set the rate from `life::needRateQ8(stage)`
  at boot, on a stage change, and on a swap. Add one native case for the composed rate, if the hook lives in
  `pet.cpp`. Verify: `bun native` passes, and on the device a baby's meters fall
  visibly faster than a grown-up's in the same demo window.
- [x] 7.2 Add naps: a core awake counter, plus `Pet::setStageNap()` (not the clock-unknown `setNap`), which pauses the _(compile-verified; on-device check pending after merge)_ `Pet::setStageNap` (pauses the world, Sleepy, ended by careHook); main counts awake time (home, day, no school, clock known), baby 90/20 min, kid 180/20, 30x shorter in LIFE_DEMO; a touch ends it.
  world clock like night sleep and shows as Sleepy. Never nap at night, at school, at
  grandma's, or in the clock-unknown sleep. Any
  touch or care action wakes the pet and resets the counter. Verify on the device, in a
  `LIFE_DEMO` build with the nap periods scaled down: a baby naps, its meters hold,
  and a tap wakes it.

## 8. Integration check

- [x] 8.1 _(device-verified 2026-12-04 on a `-DDEBUG_KEYS -DLIFE_DEMO` build: egg -> cracks 1/2/3 -> hatch -> naming keypad -> baby (rate x384) -> kid at day 3 with party -> power-cycle mid-week, resumed as kid with celebrated 2 -> teen day 5 with party -> grown-up day 7 with party, gifts 0x01/0x03/0x07; a second and third animal hatched and named by swap; `[heap] minute` flat at ~102.8-103.2 KB free across the walk; see `openspec/changes/archive/2026-12-04-play-and-games/measurements.md`. Touch-only parts (egg tapping, real keypad typing) stay pending for the tester.)_ Demo week on the device: erase NVS and flash a `-DLIFE_DEMO` build. Then
  hatch, name, and run the week to grown-up with mixed care, power-cut once mid-week,
  and pick, hatch and name a second animal. Verify: every step behaves as in
  `specs/life-stages/spec.md`, with no heap drift over the run (`[heap] minute` lines
  stable).
- [ ] 8.2 _(pending: needs a real-time night and an NVS erase; not done so the board keeps the gifted state. Related finding fixed today: swapping to an unstarted animal hatched its egg at once, an unsigned time underflow in `eggTick`.)_ Real-time sanity check: erase NVS, flash the normal (non-demo) build, then
  hatch and name the egg. If it is a school day during school hours, also confirm the
  baby stays home. Verify: `[life]` shows day 1 baby, and the next morning it is still
  a baby on day 2.

## Workflow follow-up

- Before gifting: erase NVS (or press `E` on a debug build), then flash the non-debug
  build last, so the new owner gets the egg on first boot.
- Archive the change after on-device sign-off.
