# Design

## Context

The motivation is in `proposal.md` (Why); the behaviour is in
`specs/life-stages/spec.md`. This section covers only what the code on `main` does today
that shapes the design.

- **`src/pet.{h,cpp}`** is the hardware-free care core.
  - It has one shared decay accumulator, plus `nightSleeping()`, which pauses decay,
    poop and sickness.
  - `kind-care-rules` reworks this core around a **world clock**. The world clock
    drives every need timer (decay, poop, sick onset, time sick). It pauses at night
    and at grandma's, and runs at 1/4 speed at school. The catch-up is
    `catchUpWorldMs()` followed by `Pet::catchUp(worldMs)`, and it runs in `setup()`
    after `save::restore` and the first `updateDayNight(true)`. Its care actions are
    meal, snack, drink, play, clean, tuck-in and medicine.
  - Because the world clock also drives the sick timers, the stage factor here cannot
    speed up the world clock. It has to scale only the decay steps and the poop
    interval (D13).
- **`src/io/save.{h,cpp}`** writes one NVS blob, `"pet"` (namespace `"giraffe"`).
  - The blob holds `SAVE_MAGIC` 0x69, the active index and `CareBlock sp[8]`, indexed
    by registry slot.
  - A magic mismatch wipes the blob (`freshBlob`); there is no migration.
  - Writes are throttled by `save::tick` (no more than once every 5 s, and only when
    the blob is dirty).
- **`src/main.cpp`** syncs the clock once in `setup()` (`syncTime()`: WiFi, then NTP,
  then WiFi off). It sets `s_timeSynced`; with no sync it falls back to daytime.
  - The ESP32 RTC keeps time across a soft reset, but not across power loss. NTP runs
    only at boot.
  - The species swap is latched and applied at the top of `loop()`
    (`applySpeciesSwap`).
  - The picker is built on open and deleted on close, so it adds no steady-state heap.
    While it is open, `loop()` returns early after `lv_timer_handler()`.
- **`include/lv_conf.h`** currently has `LV_USE_KEYBOARD`, `LV_USE_BUTTONMATRIX` and
  `LV_USE_TEXTAREA` set to 0. Montserrat 12 and 14 are available.
- **The spike rig** (`spike/shared/pet_rig.*`) has a single `age_` value, interpolated
  from baby (body 0.45, head 0.62, eye boost 1.15) to grown-up (1.0) with a 600 ms
  smoothstep. The feet are pinned, and the head hangs off a neck point that rides on the
  scaled body. Kid and teen, at a uniform ~70% and ~85%, are not points on that line.
- **The registry** (`src/species/registry.cpp`) holds giraffe, groundhog, flamingo,
  cheetah, duck and panda, with panda as the default.
- **Only the panda will have a rig** after `pet-parts-rig`. The rest are rigged by
  `parts-all-animals` (see D16 for the order).
- **Inactive animals today:** `save::restore` / `loadActive` restore each animal's
  care block as-is ("a power cut doesn't age the pet"). `kind-care-rules` keeps that
  ("Inactive animals stay frozen"). So the needs of an animal that isn't on screen
  don't move.

## Goals / Non-Goals

**Goals:**
- Keep all life logic (stage from date, the no-clock fallback, hatch warmth, the style
  decision, the multiplier and nap policy) in a hardware-free core module that
  `bun native` can test with a few small cases.
- Add no steady-state heap. The keyboard and the egg exist only while they are shown,
  and the accessory is one small image object.
- Keep the life records safe from care-save layout bumps.

**Non-Goals:**
- No new pet body art: stages come from rig scales only.
- No wardrobe UI. Gifts are recorded but not chosen.
- No adopting grown-ups: every animal hatches (D11).
- No changes to how the rig animates emotions (`pet-parts-rig`), and no changes to the
  decay, sick or grandma rules themselves (`kind-care-rules`).

## Decisions

### D1. A hardware-free `src/core/life.{h,cpp}`

The module is pure functions plus a POD record. `main` passes it plain inputs (local
y/m/d, a UTC epoch, elapsed ms), as it already does for `sky`.

**Contents:**
- `enum class Stage : uint8_t { Egg, Baby, Kid, Teen, Grown }` and
  `enum class Style : uint8_t { None, Sparkly, Sporty, Sleepyhead, Foodie }`.
- `stageForDay(day)`.
- `dayNumber(hatchYMD, todayYMD)`, using days-from-civil so month and year boundaries
  are exact.
- `effectiveDay(clockDay, awakeMin)`.
- `eggStep(warmth, tapPts, elapsedMs, taps)`.
- `noteCare(rec, CareKind)`.
- `decideStyle(counters)`.
- `needRateQ8(stage)` (256 = ×1).
- `napPolicy(stage)`.
- `stageProfile(stage)` → `{body, head, eyeBoost}`.

**Tests:** about four or five small Unity cases, added to `test/test_pet/` or a new
`test/test_life/`:
- stage from day, including the 30 Dec → 1 Jan case;
- the egg's minimum hatch time;
- the style tie order;
- monotonic reconciliation.

`[env:native]` `build_src_filter` in `platformio.ini` gains `+<core/life.cpp>`.

*Alternative:* put the logic in `main.cpp`. Rejected: the date maths and the style rules
are exactly the parts worth a quick native check.

### D2. A "day" is a local calendar date, not a 24-hour block

Day 1 is the local date of hatching. Each later local date adds one, and the local date
comes from `getLocalTime` with the existing POSIX `TZ`.

- This matches "on real days": the child wakes up and the pet is older.
- Combined with the party gate (D7), growth is seen in the morning, not at 23:00.
- The hatch moment is stored as a UTC epoch, and its local date is recomputed when
  needed.

*Alternative:* 24-hour blocks from the hatch time. Rejected: an evening hatch would
make every stage change happen in the evening, often while the pet is asleep.

### D3. Clock validity, the no-clock fallback, and monotonic stages

**When the clock counts as valid:** only when `syncTime()` set network time at this
boot (`s_timeSynced`). This is the same rule as `kind-care-rules`' clock-unknown
fallback, so the two never disagree about whether the date is known.

**What each record keeps:**
- `hatchEpoch` (UTC seconds; 0 = unknown);
- `awakeMin` (powered-on minutes since hatching, saturating `uint16_t`, which is enough
  for 45 days);
- the saved `stage`.

**How the stage is worked out:**
- `day = max(clockDay, 1 + awakeMin / 1440)`, and `stage = max(saved, stageForDay(day))`.
- If the clock becomes valid while `hatchEpoch == 0`, then
  `hatchEpoch = now − awakeMin × 60`, so the calendar takes over without stepping back.
- A clock that reads wrongly forward can only push the stage ahead. This is rare, and
  the result is harmless.
- `awakeMin` is updated from `loop()` once a minute, next to the day/night tick. It is
  saved through the same throttled `save::tick`.

### D4. The life records get their own NVS key, `"life"`, with their own version

The save layout was decided across all seven changes: one separate, versioned NVS slot
per feature. Care stays in `kind-care-rules`' `"pet"` blob (v2, 0x6A). Life gets the
key `"life"`, in the same namespace `"giraffe"`.

```
struct LifeRec {            // ~40 B
  uint32_t hatchEpoch;      // 0 = unknown / not hatched
  uint16_t awakeMin;        // powered-on minutes since hatch (no-clock fallback)
  uint16_t counters[4];     // sparkly, sporty, sleepyhead, foodie (saturating)
  char     name[17];        // UTF-8, up to 8 letters x 2 bytes + NUL; "" = not named yet
  uint8_t  kind;            // Unstarted, Egg, Hatched
  uint8_t  stage;           // last stage reached (monotonic)
  uint8_t  celebrated;      // last stage whose party has played (pending = stage > celebrated)
  uint8_t  warmth, tapPts;  // egg progress (0..100) and the share that came from taps
  uint8_t  style;           // Style (None until grown-up)
  uint8_t  gifts;           // bitmask: bow, star clip, tiara, sweatband, nightcap, chef hat
};
struct LifeSaveV1 { uint8_t magic /*0x4C*/; uint8_t ver /*1*/; uint8_t pad[2]; LifeRec sp[8]; };
// about 4 + 8 x 40 = 324 B
```

**Slots** use the same registry index as the care blocks (`MAX_SP = 8`). New species
must keep being appended, never reordered; this applies to the care blocks already.

**Restore** follows `kind-care-rules`' pattern: read `getBytesLength("life")`, then
dispatch on size plus `ver`.

| Stored | Action |
|---|---|
| no `"life"` key | fresh records (first boot) |
| v1 size, magic 0x4C, ver 1 | load |
| a future version | migrate its records forward, never reset them |
| anything else | fresh records, logged, no boot loop |

**Fresh records:** the panda slot is `Egg`, and every other slot is `Unstarted`. A fresh
life save also makes the panda active: `setActiveSpecies(findSpecies("panda"))`, then a
reload of its care block, then a write of the care blob's `activeIdx` through the
existing `save::writeNow`. Without this, an upgraded device could boot on another
animal.

**API:**
- `save::restoreLife()`, `save::life(slot)` and `save::markLifeDirty()`;
- the existing throttled `save::tick` also writes `"life"` when it is dirty, through its
  own dirty flag;
- `writeNow` writes whichever slot is dirty.

The care blob is never read or written by the life code, and the reverse is also true.
So a care-layout bump can never wipe the pets' names, ages and gifts.

### D5. Boot order

The order in `setup()`:
1. `syncTime()`.
2. `save::restore` (care).
3. `save::restoreLife()`. If the records were just created, make the panda active
   (D4).
4. Reconcile the clock (D3) and recompute the stage of every hatched record. Mark a
   party pending if the stage rose.
5. Set the active pet's stage rate (D13) from its stage.
6. Build the UI, then run the first `updateDayNight(true)`.
7. Run the `kind-care-rules` boot catch-up (`catchUpWorldMs()` then
   `Pet::catchUp(worldMs)`), which therefore uses the gentler, recomputed stage. It is
   skipped if the active record is an `Egg`.
8. If the active record is an `Egg`, show the egg screen. If it is not named, open the
   keyboard.

The same egg and keyboard checks run at the end of `applySpeciesSwap`.

### D6. The egg is drawn, not art

The egg is one `lv_obj` styled as an ellipse (radius `LV_RADIUS_CIRCLE` on a
taller-than-wide box), in the active species' `EggLook` base colour, with 3–5 children
in its mark colour, laid out by its pattern (D16). Cracks are drawn with an existing
`draw::obj` custom draw callback (lines), as the kite and sparkle are.

**On screen:**
- A tap wobbles the egg with a short rotate or x-offset tween.
- While the egg is up, the pet image or rig, the controls and the meters are hidden.
- The care buttons are not wired to actions, and BOOK-hold is ignored.
- A screen-wide press handler adds warmth.

**Numbers:**
- passive warmth: 1 point every 5 s, so 100 points take about 8 minutes;
- each tap: 2 points, at most one tap counted per 250 ms;
- tap points are capped at 60, so the fastest hatch is about 40 × 5 s ≈ 3.3 minutes.

**Hatch:** a sparkle burst (`candy-redesign` particles, or a fallback of a few LVGL
dots) with a `tr("hatched")` banner ("Hoera, ik ben er!"), then the rig is shown with `stageProfile(Baby)` set instantly, then the keyboard
opens. The egg objects are deleted.

### D7. The growing-up party is gated, and plays once

**Gate:** the party plays when the active record has `stage > celebrated`, and:
- the pet is home (`Presence::Home`: not at school or grandma's);
- the pet is not night-sleeping or napping;
- no modal (picker or keyboard) is open;
- a touch arrives.

This means a midnight boundary is seen in the morning. Until the party plays, the rig
stays at the `celebrated` stage's profile, while the needs multiplier already follows
the real `stage`.

**Sequence (about 5 s):**
1. A confetti burst (`candy-redesign`'s particle system, ≤8 live; fallback: LVGL dots).
2. A banner from `tr("grew_kid"/"grew_teen"/"grew_adult")` with the name, for example
   "Bao is nu een kind!" (`candy-redesign` banner; fallback: a label).
3. The rig tweens to the new profile (600 ms).
4. The gift pops onto the head.

**After the party:** `celebrated = stage`, and the record is saved. A skip across
several stages plays one party for the newest stage and sets every skipped gift bit.

### D8. Stage scales are a per-stage profile on the rig

The core table:

| Stage | body | head | eye boost |
|---|---|---|---|
| Baby | 0.45 | 0.62 | 1.15 |
| Kid | 0.70 | 0.70 | ~1.08 |
| Teen | 0.85 | 0.85 | ~1.04 |
| Grown | 1.0 | 1.0 | 1.0 |

`pet-parts-rig` promises a proportions API and live anchors (head top, mouth, feet) in
`src/rig/`. This change uses them as `PetRig::setProportions(RigProportions{body, head, eye}, tweenMs, nowMs)` and the
head-top anchor; rename these to match what lands. The profile setter generalises the
spike's
`setBaby` by tweening from the current profile to the target. The rig also needs a
head anchor: the screen point and current head scale that `onHead()` already computes.

If `pet-parts-rig` lands without these, this change adds them to the rig module. That
is small: the spike's three `lerpf(BABY_*, 1, age_)` lines become lerps between two
profiles.

The grown-up stays at exactly 1.0, so it keeps the spike's plain-blit fast path. Kid and
teen use the scaled path for four days. The spike measured scaled redraws at about
15–20 ms, and task 3.3 checks this on the device.

### D9. Accessories are tiny parts on one image object

There are six small images, about 24×20 px each (RGB565A8, roughly 1.5 KB each, about
9 KB in all): bow, star clip, tiara, sweatband, nightcap and chef hat.
- The source PNGs live in `img/accessories/`.
- They are converted to `const` LVGL images by `pet-parts-rig`'s parts tool
  (`tools/cut_parts.py`) into `src/art/accessories.{c,h}`.

There is one `lv_image` above the rig. Each rig update places it at the head anchor plus
a per-accessory offset (the top of the head), scaled by the head scale. Only the most
recent gift is worn. No accessory is shown for animals without a rig.

### D10. Style counters are normalised and mash-proof

`main` calls `life::noteCare(kind)` at the care action sites:
- CLEAN adds to sparkly, but only if there was poop or Hygiene was below 100;
- PLAY adds to sporty;
- BOOK/read, and a tuck-in within 60 minutes of bedtime (the `kind-care-rules`
  tuck-in action, on the same "on time" rule as its grumpy-morning check), add to
  sleepyhead;
- a snack (`kind-care-rules`) adds to foodie.

**Mash-proofing:** each counter accepts at most 4 points per hour, so mashing one button
cannot force a style. Counting happens only while the animal is active and is a baby,
kid or teen.

**The decision at grown-up:**
- `score[i] = counters[i] × 256 / REF[i]`, where `REF` is the expected count for six
  days of balanced care. Starting guesses, to be tuned on the device: sparkly 30,
  sporty 40, sleepyhead 18, foodie 18.
- The highest score wins; ties go sparkly, sporty, sleepyhead, foodie; an all-zero
  count gives sparkly.

**Favourite flourish:**
- It runs at most once every ~4 minutes, while the pet is home, Happy and awake.
- sparkly: a particle burst. sporty: a 2-frame rig hop (a y-offset on the feet).
  sleepyhead: closed eyes plus an open mouth for about 1 s. foodie: a snack picture
  bubble (`candy-redesign`; fallback: none).

`play-and-games` may later call `noteCare` for cuddle, bath or games. That is their
choice and is not specified here.

### D11. Multiple animals: every animal is its own egg

**Each animal keeps its own record**, and age comes from its own `hatchEpoch`, so a
hatched animal ages whether or not it is on screen.
- This is a birthday, not a care counter. Days at grandma's, at school, or with a flat
  battery all count, as the calendar says. Neglect therefore never "loses" age (kind).
- It needs no bookkeeping on swap, and it survives power loss for free.
- "Only the active one ages" would need per-animal active-time sums, which fit badly
  with "real days".

**Needs of inactive animals stay frozen.** This is today's behaviour: per-species care
blocks are restored as-is, and `kind-care-rules` keeps it. So a baby that is not on
screen never gets hungrier, and having several babies never multiplies the care load.
On return it may be a stage older, with its party pending and needs as they were left,
plus the active-animal catch-up rules.

**Lifecycle per slot:** `Unstarted`, then `Egg` the first time the animal becomes
active (at a fresh boot for the panda; on its first pick for any other animal), then
`Hatched` (with `hatchEpoch` and day 1).
- An inactive egg is frozen: it gains no warmth.
- Style counters run only for the active animal.

**Picker:** a hatched tile shows the icon and the label
`rec.name[0] ? rec.name : sp.displayName`.
- An `Unstarted` or `Egg` tile shows a 40 px drawn egg in that animal's look (D16), in
  place of the icon. This is the same `draw::obj` egg drawer at a smaller scale; no
  extra image.
- A species with no parts rig shows the egg dimmed with a "z" (sleeping), and
  `onPickerTile` ignores taps on it.

**Top bar (if `candy-redesign` has landed):** its name slot gets the same label, and its
age slot gets `tr("age_fmt")`. The age slot is empty for an egg. Without
`candy-redesign` there is no top bar, and nothing is shown.

### D11b. Hatch day is a home day

`main` already feeds `pet.setSchool()` from `inSchool()` once a minute
(`kind-care-rules` D5). It now passes `inSchool(...) && !life::schoolExempt(rec, day)`.
`schoolExempt` is true for an `Egg`, while naming is pending, and for a baby on day 1.
This keeps the just-hatched baby at home, where the child plainly is, and the egg
and naming flow can never be hidden by the "see you after school!" screen. From day 2,
babies go to school like everyone else, which is the kind choice: the 4× slowdown
covers the child's real school hours, and the stage factor composes with it.

*Alternative:* babies skip school entirely. Rejected: a baby left home alone with
×1.5 decay through a 7-hour school day would empty its needs while the child is at school.

### D12. The naming keyboard is an `lv_keyboard`, built on open

**Config:** enable `LV_USE_BUTTONMATRIX`, `LV_USE_KEYBOARD` and `LV_USE_TEXTAREA` in
`include/lv_conf.h`.

**The modal** is full-screen, like the picker:
- a title from `tr()` (D15);
- a one-line `lv_textarea`:
  - `set_max_length(8)`. With `LV_TXT_ENC_UTF8`, LVGL counts this limit in
    characters, not bytes; task 3.2 checks that on the device.
  - `set_accepted_chars` with A–Z, a–z and the accented set: é è ê ë à ç ï ö ü, plus
    their capitals.
  - It uses `candy-redesign`'s font, which carries the Dutch diacritics. The built-in
    Montserrat 14 is ASCII-only, so the accents need that font.
- an `lv_keyboard` with two custom maps:
  - `USER_1`: three QWERTY letter rows, then `[é ë] [⌫] [OK]`;
  - `USER_2`: the accented row `é è ê ë à ç ï ö ü` (9 keys), then `[abc] [⌫] [OK]`.
  
  The accent key flips between them with `lv_keyboard_set_mode`.
- keys of about 30×38 px.

**Behaviour:**
- On `LV_EVENT_VALUE_CHANGED` the text is normalised to "first upper, rest lower".
  `toupper` is ASCII-only, so a 9-entry table maps é/É, è/È, ê/Ê, ë/Ë, à/À, ç/Ç, ï/Ï,
  ö/Ö and ü/Ü. All nine are 2 bytes in UTF-8.
- The name is stored as UTF-8 in `name[17]` (D4). 8 letters of at most 2 bytes each fit
  with the NUL. The save copies it with a byte bound, and a truncated multibyte tail
  is dropped on load.
- On `LV_EVENT_READY` (the OK key), the name is saved if it is non-empty. An empty name
  is ignored.
- It opens pre-filled with `displayName`.
- While it is open, `loop()` takes the same early-return path as the picker.
- It is deleted on close; `logHeap` around open and close confirms that it adds no
  steady-state heap.

### D15. All life texts go through `ui-text`

`kind-care-rules` adds the `ui-text` capability: an EN+NL string table, `tr(key)`, and
Dutch as the default. This change adds its keys to that table and never hard-codes UI
text. Banners with a name are built from a `%s` template. The name itself is never
translated.

| Key | NL (default) | EN |
|---|---|---|
| `egg_hint` | Tik op mij, dan word ik warm! | Tap me to keep me warm! |
| `hatched` | Hoera, ik ben er! | Hooray, I hatched! |
| `name_title` | Hoe heet ik? | What's my name? |
| `name_ok` | OK | OK |
| `name_abc` | abc | abc |
| `grew_kid` | %s is nu een kind! | %s is a kid now! |
| `grew_teen` | %s is nu een tiener! | %s is a teen now! |
| `grew_adult` | %s is groot geworden! | %s is all grown up! |
| `stage_baby` | baby | baby |
| `stage_kid` | kind | kid |
| `stage_teen` | tiener | teen |
| `stage_adult` | volwassen | grown-up |
| `age_fmt` | %s · dag %d | %s · day %d |

The wording must fit the banner and the top bar's age slot. "volwassen · dag 12" is the
longest age line, and task 3.4 checks it. If `ui-text` has not landed when this change
is built, a local two-column table with the same keys stands in, and is folded into
`ui-text` later.

### D13. Babies need more: a multiplier and a nap flag on the care core

**The multiplier:** `needRateQ8(stage)` returns 384 (baby), 320 (kid) or 256 (teen and
grown-up).
- `main` passes it to `Pet::setStageRateQ8()`, which this change adds to the care core.
- It does **not** speed up the world clock, because that clock also drives the sick and
  grandma timers. Instead, the decay interval and the poop interval are divided by the
  factor, with both still measured in world time.
- School mode (world time at 1/4 speed) therefore composes multiplicatively by itself.
- `Pet::catchUp(worldMs)` uses the same scaled intervals, so the catch-up follows the
  stage too.

**Naps:** `napPolicy(stage)` returns the awake period and the nap length.
- baby: 90 min awake, then a 20 min nap;
- kid: 180 min awake, then a 20 min nap;
- teen and grown-up: no naps.

The core counts awake daytime ms. It does not count at night, at school, at grandma's,
or in `kind-care-rules`' clock-unknown sleep. When the awake period is reached it sets
a new `Pet::setStageNap(true)` (the existing `setNap`/`napping` is the clock-unknown nap and stays separate). Napping pauses the world clock exactly like night sleep, so
needs and sick timers hold, and it shows as Sleepy. Any touch or care action ends the
nap and resets the awake count.

### D14. Light verification aids

**`DEBUG_KEYS`:**
- `g` adds one day (`hatchEpoch −= 86400`, `awakeMin += 1440`);
- `H` hatches now;
- `E` resets the life records to fresh (an egg);
- `y` prints the counters and the style the pet would get.

**`-DLIFE_DEMO`:** a day lasts 3 minutes (the day number is computed from uptime), for
watching a whole week in about 20 minutes, like `DAYNIGHT_DEMO`. Nap periods and the
flourish interval scale down by the same factor.

**Serial trace:** `[life]` lines for hatch, name, stage, party, style and nap.

### D16. Egg looks in the descriptor, and the order with `parts-all-animals`

**Egg look:** `species.h` gains a small `EggLook` in `Species`:
```
enum class EggPattern : uint8_t { Plain, Spots, Patches, Speckles };
struct EggLook { uint16_t base, mark; EggPattern pattern; };
```
It is pure data, keeping the "nothing species-specific outside the descriptor" rule.
The egg drawer (D6) is one function that reads it. Starting looks, to be tuned on the
device:

| Animal | Look |
|---|---|
| giraffe | cream, brown patches |
| groundhog | tan, brown speckles |
| flamingo | pink, light-pink spots |
| cheetah | golden, black spots |
| duck | pale yellow, light-blue speckles |
| panda | white, black patches |

**Order: the gate, not a hard dependency.** Hatching makes a baby through the rig, so
an animal needs its parts before it can hatch.
- Recommended order: `pet-parts-rig`, then `parts-all-animals`, then `hatch-and-grow`.
  With that order, every animal is hatchable on day one.
- The spec still carries a gate: a species with no parts rig shows a sleeping egg tile
  and can't be picked. Why the gate over a hard ordering rule:
  - it makes this change safe to land in either order;
  - it protects any future animal added before its parts are cut;
  - it costs one descriptor check.
- If `hatch-and-grow` does land first, the other five are briefly unpickable until
  `parts-all-animals` lands. That is fine before gifting, but a reason to keep the
  recommended order.

## Risks / Trade-offs

- **[The sibling changes aren't written yet, so their hook names are unknown]** →
  Specs describe the needed hooks as behaviour. Task 1.1 aligns with whatever
  `pet-parts-rig` and `kind-care-rules` actually landed, before coding.
- **[Kid and teen redraw on the scaled path for four days]** → The spike's baby was
  15–20 ms (max 30 ms from flash), and the active animal's parts are in RAM. Measure on
  the device. If it is tight, snap the scales to exact LVGL scale integers (179/256 and
  218/256) so nothing tweens while idle.
- **[The keyboard widgets add flash]** → Expect about 15–25 KB of code. Check the
  partition headroom in the build output. Heap is only used while the keyboard is open.
- **[No WiFi at all means slower growth]** (the powered-on count stalls while the
  battery is flat) → This errs on the kind side. It is never a punishment, and it
  catches up to the calendar as soon as a sync succeeds.
- **[Registry reorder misaligns the slots]** → This is the same convention as the care
  blocks. A comment in `registry.cpp`: append only.
- **[Mashing to force a style]** → A per-hour cap per counter.
- **[A party nobody sees (screen dimmed, nobody around)]** → It waits for a touch, and the
  pending state is saved.
- **[Old dev devices boot into an egg after this flash]** → This is intended for the
  gift. Developers can use `H` to skip it.

## Migration Plan

- First flash of this change: there is no `"life"` key, so fresh records are created.
  The panda becomes the active egg, and the others are `Unstarted`. The care blob is
  untouched; each animal's needs are set to full when it hatches.
- Rollback: older firmware ignores the `"life"` key, so the device runs as before.
- Before gifting, erase NVS or press `E` (on a `DEBUG_KEYS` build), so the new owner gets the egg
  on first boot. Flash the non-debug build last.

## Open Questions

These can be decided on the device without changing the specs:
- tuning values: the egg warmth rate, the style `REF` weights, nap lengths, and the
  flourish interval;
- the exact look of the six accessories and the egg's spot colours (`candy-redesign`'s
  palette, once it lands);
- the banner wording for each stage.
