# Tasks

Prerequisites on `main`: `candy-redesign`, `kind-care-rules`, `hatch-and-grow` and `play-and-games`. Each numbered group is one story: build it, `bun upload`, verify it on the device, and commit it. Light checks only.

## 1. Rooms skeleton and slide measurement

- [ ] 1.1 Set `LV_USE_TILEVIEW 1` in `include/lv_conf.h`. In `ui::buildScene` (`src/ui.cpp`), create a horizontal 5-tile `lv_tileview` with drag scrolling off, and make the existing scene tree the Grove tile's children. Add the overlay container above it, and move the pet, foreground pool, kick ball, kite and `play-and-games` objects there from `src/main.cpp` (design D1). Verify on device: the grove scene, pet, eating, play and kick look exactly as before.
- [ ] 1.2 Add `src/ui/rooms.{h,cpp}` with plain-coloured placeholder backdrops, the arrow tabs (at least 32×56 px, the inward one only at the ends), the dots, and the room name shown briefly in the top-bar status slot through `tr()`. Add NL/EN `ui-text` entries for the room names (Slaapkamer, Badkamer, Tuin, Keuken, Spelhoek). The name shows in Dutch by default. The tabs call `lv_tileview_set_tile_by_index` with animation on. Verify on device: tapping the tabs reaches all five rooms in order (Bedroom, Bathroom, Grove, Kitchen, Games corner) with their Dutch names shown, the ends don't wrap, and the pet stays put while rooms change.
- [ ] 1.3 Measure. Log each frame's time during a Grove→Kitchen slide and the total slide time, plus `logHeap` after the build. Keep the animation only if every frame is under about 45 ms and the slide is under 400 ms; otherwise switch to `LV_ANIM_OFF`. Record the numbers in the commit message. Verify: the serial log shows the frame times, and the chosen mode matches the rule.

## 2. Swipes, taps and navigation rules

- [ ] 2.1 Add the full-screen world-input object at the bottom of the overlay (design D2). On release, a swipe (`|dx| ≥ 60` and `|dx| > 2|dy|`) moves one room, with the 160 ms re-press bridge; a tap under 10 px is passed to a grove hit-test stub. Verify on device: a swipe across the sky changes room; a 20 px wobble doesn't; a long rub that starts on the pet never changes room.
- [ ] 2.2 Add `navAllowed()` and pinning. Navigation is off and the tabs are hidden in the Bath, Bedtime, Menu and game modes. A tuck-in pins the view to the Bedroom; egg, away and school pin it to the Grove. Verify on device: in a bath, a swipe moves only the sponge; after the lamp tap the view sits in the Bedroom with no tabs; using the care-rules `DEBUG_KEYS` to send the pet to grandma's returns the view to the Grove.

## 3. Indoor rooms and per-room poop

- [ ] 3.1 Draw the four indoor backdrops in `src/ui/rooms.cpp` (design D4): the wall and floor in theme day/night colours, the window with `SKY_COLOR` and the sun or moon, and the furniture, culled against the clip area. `setSkyPhase` invalidates them. Verify on device with `DAYNIGHT_DEMO 1`: every room's window and chrome follow the phase, and no furniture covers the pet.
- [ ] 3.2 Give each tile its own four poop objects, with the Grove keeping the existing `s_poop` in its layer, and have `ui::setPoops` show the count in every tile (design D5). Verify on device with `DEBUG_KEYS` `o`: the poop appears in every room at the same spots, and grass is still in front of the poop in the grove.
- [ ] 3.3 Run `ui::animateScenery()` only while the Grove tile is on screen (design D6). Verify on device: indoors, the serial log shows that the scenery isn't animating, and returning to the Grove shows clouds and grass moving.

## 4. Per-room action bars and care in its room

- [ ] 4.1 Build the five room bars with `candy-redesign`'s list-driven builder, extended to return a bar handle so several bars can coexist, and show only the current one (design D3). The Kitchen has meal, drink and snack. The Bathroom has bath and medicine. The Bedroom has bedtime and BOOK, with BOOK's hold-for-picker using its touch area. The Games corner has catch, memory and quick play. The Grove has the stars widget placeholder plus the animals button, or call-home while away. Remove `kind-care-rules`' single context control. Verify on device: each room shows exactly its buttons, every button's touch area is at least 56×44 px, and inapplicable buttons rest (medicine when well, bedtime by day).
- [ ] 4.2 Wire care into its room. The bath and its sponge run in the Bathroom. Bedtime's lamp and blanket show only in the Bedroom, with the bed drawn behind the pet. Meals, drinks and snacks are given in the Kitchen. Games start from the Games corner, switch instantly to the Grove's sky for catch (design D4b), and return to the corner. Verify on device: a full bath, a bedtime, a snack and a catch round each happen in their room, and the catch round shows the biome sky and then returns to the corner.
- [ ] 4.3 Picker and meter links. The Grove's animals button and the Bedroom's BOOK hold open the picker, but only in Normal mode. Tapping a heart meter moves to its room (tummy and drink → Kitchen, fun → Games corner, clean → Bathroom) without performing an action. Verify on device: each meter lands in its room and nothing is eaten; the picker opens from the Grove in one tap.
- [ ] 4.4 Update `README.md`'s controls description and the `docs/` controls layout notes (`docs/architecture.md` §10 action bar) for rooms and per-room bars. Verify: `grep -rn "Five actions\|5 action buttons" README.md docs/` finds only the updated text.

## 5. Grove rules, stars and saving

- [ ] 5.1 Add the hardware-free `src/core/grove.{h,cpp}` with `groveDay`, `earn`, `score`, `level` and `flowers` (design D8: a wake-to-wake day, and `earn` scores before it resets). Add it to `[env:native]` in `platformio.ini`. Add about 6 small Unity tests in `test/`:
  - three stars credit once across repeated `score` calls;
  - two stars credit nothing;
  - a tuck-in at 00:20 and a meal at 06:50 belong to the previous evening's day;
  - a star earned on a new day first credits a good old day;
  - levels arrive at 1, 3, 5 and 8;
  - good-care days never decrease.

  Verify: `bun native` passes.
- [ ] 5.2 Add `src/io/grove_save.{h,cpp}`: the versioned `grove` key with the global `poweredOnMin` no-clock counter, saved at most every 15 min, and defaults when absent (design D8, D9). Compute the grove day from the local time and the care-rules wake time, or from `poweredOnMin` when the clock is unknown. Call `score` at the wake transition, at boot and on species activation. Verify: the serial log prints `[grove] <species> day=… stars=… good=…` at boot, and the values survive a reboot.
- [ ] 5.3 Hook the stars at the existing care points in `src/main.cpp`: meal → tummy; a counted game, quick play or cuddle session → fun; bath complete → clean; `tuckIn` → bedtime. Fill the Grove bar's stars widget, with a sparkle when a star is earned on the Grove. Verify on device: a meal and a bath fill two stars in the Grove bar, and a swap to another animal shows that animal's own stars.

## 6. Unlocks in every biome

- [ ] 6.1 Add the optional `const GroveLayout* grove` to `Biome` in `src/species/species.h`, null by default, and leave the existing initializers unedited. Add `src/ui/grove.{h,cpp}` with the default treehouse (own trunk), swing, pond (`SKY_COLOR` fill) and flowers draw functions, inserted after the trees and after the grass respectively (design D7). Add a `DEBUG_KEYS` `G` key (+1 good-care day) for verification. Verify on device: pressing `G` eight times on the panda, the duck and the flamingo shows flowers, then a pond at 3, a swing at 5 and a treehouse at 8; nothing covers the pet or a poop; grass sways in front of the swing; the pond darkens at night.
- [ ] 6.2 Add the tap reactions (the swing sways, the pond ripples, a flower wiggles) through the world-input hit-test. Verify on device: each reacts to a tap, and the needs and stars are unchanged.
- [ ] 6.3 Add the morning reveal, with the NL/EN `ui-text` entries for "Je tuin groeit!" and the unlock names (design D4c): when `pendingReveal` is set and the pet is awake, home and in Normal mode, show the banner, then a burst at the newest unlock when the Grove is shown, then clear the flag and save. Verify on device with the care-rules `DEBUG_KEYS` fast-forward through a night after earning 3 stars: the banner shows once at wake and doesn't repeat after a reboot.
- [ ] 6.4 Tune the default positions per horizon on all six animals, and add a `GroveLayout` only for a biome whose props clash. Verify on device: a full grove in each of the six biomes looks clear of the pet, the poop and the bar.

## 7. Docs and integration

- [ ] 7.1 Update `CLAUDE.md`:
  - the rooms tileview with the pet on an overlay;
  - the world-input object owns swipes, while drags on the pet are cuddles;
  - five prebuilt bars, no allocation on room change;
  - the grove rules are core and credit once per day, and levels never decrease;
  - the `grove` NVS key;
  - the optional `GroveLayout`;
  - the new test count.

  Verify: `CLAUDE.md` mentions each one and the test count matches `bun native`.
- [ ] 7.2 30-minute soak. Move through all rooms 50 times and do one care action in each, run a game, swap animals, and do a full grove via `G`. Verify on device: no reboot or freeze, the `[heap]` minute logs stay flat, and the grove, stars and rooms are right after a power cycle.

## Workflow follow-up

- Before archiving, re-copy `touch-controls` "Action buttons" from `openspec/specs/touch-controls/spec.md`, which will hold `play-and-games`' version by then, and re-apply this change's per-room edits.
- **If `kind-care-rules` has been archived,** add a MODIFIED `care-rules` "Every care action is reachable" delta that says each action is reachable in its room, and drop the duplicate wording from `world-rooms`.
- **If `play-and-games` has been archived,** do the same for `mini-games` "Play menu": the Games corner bar replaces the panel.
- Run `openspec validate grove-and-rooms --strict`, then archive after the user has verified on the device.
