# Proposal: kind-care-rules

## Why

The pet is meant for a child, and today's care rules are tuned for a demo. A full need empties in about 1 h 40 min. The pet turns Sick 20 s after Hunger or Hygiene reaches 0. A fast-mash gag kills it. A power cut freezes the clock. The agreed design says the pet never dies and never punishes, and that it fits a school-day routine. The rules have to change before any of the new look (candy-redesign) or growing up (hatch-and-grow) can build on them.

## What Changes

- **Slower needs.** Hunger, Thirst and Fun empty in about 8 h of awake time. Hygiene drops through slower poops that keep counting at the poop cap, so it also empties in about 8 h. Everything stays paused while the pet sleeps at night (as today).
- **School mode.** Mon–Fri 08:30–15:30 the pet is "at school" ("see you after school!"). Every world clock runs 4× slower. The child can call it home early.
- **Sick becomes a lasting state.** The pet gets sick after 2 h with Hunger or Hygiene at 0. It stays sick until it gets medicine or two care actions. The timers are saved.
- **Grandma instead of death.** After a day sick, the pet goes to grandma's: everything freezes. Tapping the house calls it home with every need at least half full, no poop, not sick and nothing else lost.
- **Meal vs snack, and weight.** FEED becomes a meal that fills the tummy. A new snack adds Fun and weight. Play burns weight. Weight is kept in a bounded range and never punishes.
- **Bedtime and lights out.** The pet's night uses a compiled-in bedtime and wake time. The child tucks it in (lights out). If nobody tucks it in within 1 h of bedtime, it is slightly grumpy the next morning (mood only).
- **Gentle boot catch-up.** On boot with NTP time, the active pet catches up on the time it was off. Night and school rules apply to that time. The catch-up is capped at 4 h of awake time and never pushes a need below one heart. Then it says "I napped while you were gone!"
- **Clock-unknown fallback.** Without WiFi/NTP, there is no catch-up, school or bedtime. The pet naps after 2 h untouched, so an offline night can't make it sick.
- **New core actions:** `snack`, `medicine`, `tuckIn`, `callHome`. FEED becomes `meal`. Each action gets a minimal placeholder control on today's UI, one context button. candy-redesign restyles it later.
- **Save v2.** The save version is bumped with an explicit migration from the current v1 (`SAVE_MAGIC` 0x69) layout, so no animal loses its stats. New saved fields: weight, sick and away state, the sick timers, the bedtime flags, and a last-seen timestamp. A periodic heartbeat save keeps last-seen fresh.
- **Dutch and English text (`ui-text`).** All user-visible text moves into one compiled string table (NL + EN), looked up with `tr(id)`.
  - Dutch is the compiled default. First-time setup (a later change) can override it with a language choice.
  - A missing Dutch text falls back to English.
  - This change's new messages and context-button labels go through it. So do the strings it touches: FEED/DRINK/PLAY/CLEAN, the meter letters, and the picker texts.
  - Until candy-redesign ships a font with é ë è ï ö ü, the Dutch texts are ASCII-only.
- **Compiled-in settings.** A new `include/care_config.h` holds the school days and times, bedtime and wake time, and the birthday. These are defaults: `first-time-setup` lets a grown-up override them on the device, and this header stays the fallback.
- **BREAKING (behaviour):** the fast-mash death/revival gag is removed. The pet never dies. A saved `dead=1` migrates to "at grandma's".

## Capabilities

### New Capabilities
- `care-rules`: the pet's needs and how they change over time. It covers decay pace, school mode, sickness and recovery, going to grandma's and coming home, meal/snack/weight, bedtime grumpiness, catch-up after power loss, the clock-unknown fallback, care-state persistence, and the minimal controls that reach each care action.

- `ui-text`: the compiled NL/EN string table, the current language (default Dutch), the English fallback, and the rule that text only uses characters the font can draw.

### Modified Capabilities
- `touch-controls`: removes the "Fast-mash death and revival" requirement, because the pet can no longer die.

## Non-goals

- **Visuals beyond showing a state.** Heart meters, round buttons, theme, sparkles, speech bubbles and seasonal or birthday decorations belong to **candy-redesign**. It also restyles the placeholder context button and the text labels added here.
- **Rig poses for the new states** (grumpy, at school, at grandma's). These belong to **pet-parts-rig**. Here they fall back to existing whole-sprite art, or the pet is hidden.
- **Life stages and age.** Egg, hatching, real-day ageing, "babies need more care" and personality come from **hatch-and-grow**, which builds on these rules. This change only promises that going to grandma's never resets progress.
- **Bedtime blanket and lights-out interaction art, cuddles, baths, and games.** These belong to **play-and-games**.
- **Rooms and grove progression.** These belong to **grove-and-rooms**.
- **A phone or web settings page.** It is a possible later change. For now, settings are compiled in.
- **Retrying NTP after boot.** WiFi stays a one-shot at boot (heap constraint).
- **Sound, the LED and the light sensor.** No change.

## Impact

- **Core (hardware-free, `bun native`):**
  - `src/pet.{h,cpp}`: new constants, state, actions and presence.
  - New `src/core/care.{h,cpp}` for the pure schedule and catch-up math.
  - `platformio.ini` `env:native` `build_src_filter` gains `+<core/care.cpp>`.
  - `test/test_pet/test_pet.cpp`: hard-coded FEED values updated, plus a few new tests.
- **Settings:** new `include/care_config.h`.
- **Save:** `src/io/save.{h,cpp}` gets the v2 layout, the v1 migration, last-seen and the heartbeat write.
- **Main:** `src/main.cpp` changes in these places:
  - the night window and the school window are fed to the pet;
  - the catch-up runs at boot;
  - the context button and the state labels;
  - prank `die()`/`revive()`/`s_dead` are removed;
  - the `DEBUG_KEYS` fast-forward keys.
- **Render:** `src/render/sprite.cpp` gets the emotion→pose fallback for the new Grumpy emotion. `src/ui.{h,cpp}` gets the placeholder context button and status label.
- **Text:** new hardware-free `src/core/text.{h,cpp}` (the table and `tr()`), with `+<core/text.cpp>` in `env:native`. `src/ui.cpp` (`BTN_LABEL`, `METER_LABEL`) and the picker labels in `src/main.cpp` switch to `tr()`.
- **Docs:** `CLAUDE.md` and the `package.json` help text (test count, save magic, new rules).
- **Dependencies:** candy-redesign adds the font glyph range for Dutch diacritics. first-time-setup adds the language choice and persists it.
- **Other dependencies:** **hatch-and-grow** depends on this change. **candy-redesign** restyles its controls.
