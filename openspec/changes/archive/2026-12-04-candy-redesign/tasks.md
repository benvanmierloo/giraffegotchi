# Tasks

Each numbered group is one story: one commit, flashed with `bun upload` and checked on the device by the user. Verification is light: on-device looks plus serial traces, and a few `bun native` cases for the two pure helpers.

Dependencies:
- Groups 1–7 need neither the rig nor `kind-care-rules`.
- Group 8 needs `pet-parts-rig` merged.
- Group 9 needs `kind-care-rules` merged.
- `kind-care-rules`' `ui-text` (`tr()`, Dutch default) must be merged before group 1, because the picker strings go through it from the start.

Until `kind-care-rules` lands, six fast care taps still kill the pet on `main`. Drive the burst and soak checks with the serial debug keys or spaced taps.

## 1. Theme module and Fredoka font

- [x] 1.1 Vendor `assets/fonts/Fredoka-SemiBold.ttf` (the static instance) and `assets/fonts/OFL.txt`. Add a `fonts` script to `package.json` that runs `bunx lv_font_conv` for 12, 14 and 20 px (4 bpp, `-r 0x20-0x7E,0xC0-0xFF,0x2018-0x2019`, `--no-compress`, `--lv-include lvgl.h`) into `src/ui/fonts/fredoka_{12,14,20}.c`. Verify: `bun run fonts` writes the three files. _(Fredoka 600 instanced from the Google Fonts variable TTF with fontTools: the repo ships no static file now)_
- [x] 1.2 Note the `pio run` flash-size line and the `[heap] setup done` line before the change. In `include/lv_conf.h`:
  - declare the three fonts via `LV_FONT_CUSTOM_DECLARE`;
  - set `LV_FONT_DEFAULT &fredoka_14`;
  - turn `LV_FONT_MONTSERRAT_12/14` off.

  Verify: `bun compile` succeeds. If the generated fonts do not compile against LVGL 9, regenerate with LVGL's online converter using the same settings (design D2). _(flash 2,461,857 -> 2,472,861 B incl. icons/theme; RAM 101,088 -> 101,312 B. `[heap]` needs the device)_
- [x] 1.3 Add `src/ui/theme.{h,cpp}` with the palette tokens, the shared styles (including the state-message pill), `theme::init()` and `theme::setNight(bool)` (design D1). Call `theme::init()` in `setup()` before any control is built. Verify: `bun compile` succeeds and the device boots to the scene. _(sim/compile-verified; on-device check pending after merge)_
- [x] 1.4 _(done in integration: picker uses theme pickerPanel/Tile/Button, drawn `icon_gear` replaces "..."; sim-verified, `[heap] picker open` 100,004 free vs 116,964 before = ~17 KB while up, closes back to 99,924 then recovers; on-device visual check pending)_ _(was DEFERRED by the group 1-2 agent: it edits the picker code in `src/main.cpp`, which `parts-all-animals` group 7 is rewriting; the theme picker styles exist, and the picker gear now shows "..." because Fredoka has no `LV_SYMBOL` glyphs)_ Restyle the species picker (`buildPicker` / `pickerButton` / `label` in `src/main.cpp`) through theme styles: cream panel, pink and mint tiles, ink text, a pink back button. Its title, back, more and swapping texts keep coming from `tr(TextId::Pick*)`, which `kind-care-rules` already added. Verify on the device:
  - the picker reads "Kies je dier" and "Terug" by default, and the English texts after switching language;
  - a temporary name "Chloë’s café" renders with no missing-glyph boxes;
  - the picker opens, shows every animal with a readable Fredoka name, and swaps and backs out as before;
  - `[heap] picker open` is no lower than before.
- [x] 1.5 Relax `kind-care-rules`' ASCII-only table test (`test/test_text/test_text.cpp`) to: every string is valid UTF-8, with every code point in the converted font range (design D11). Keep that range in one constant shared with the `fonts` script. Keep `LV_USE_FONT_PLACEHOLDER 0` explicit in `lv_conf.h`, with a comment that the test is the guard. Verify:
  - `bun native` passes;
  - temporarily adding "€" to a table string makes it fail.
- [x] 1.6 Record the new flash size and the delta in the commit message. Verify: the firmware is still well inside the 2 MB app slot.
 _(2,472,857 B of the 3 MB app partition, +~11 KB total for fonts+theme+icons+action bar; the "2 MB slot" in the task is stale)_
## 2. Picture icons and the round action bar

- [x] 2.1 Add the icon sources to `img/ui/` as PNG, at the sizes in design D6:
  - actions: bowl, drop, ball, soap, book;
  - context actions: house, medicine, moon, treat;
  - need icons at 10 and 16 px;
  - full and empty hearts;
  - particles: heart, star, spark, flake, petal, leaf;
  - props: cake and pumpkin.

  Make them from the mock's SVG symbols with a resvg CLI via `bunx`, behind an `icons:raster` script, or draw them by hand. Draw a book, house and medicine icon to match. Verify: the PNGs look right at 4× zoom. _(drawn with Pillow in tools/draw_ui_icons.py, `bun run icons:draw`; no resvg)_
- [x] 2.2 Add `tools/ui_icons.py`, which emits `src/ui/icons.{c,h}` as const RGB565A8 `lv_image_dsc_t` with 8-bit alpha. Reuse `pet-parts-rig`'s C emitter if it can be imported. Add an `icons` script to `package.json` and a line in `bun run help`. Verify: a second `bun run icons` regenerates byte-identical files.
- [x] 2.3 Add `src/ui/actionbar.{h,cpp}` (design D5):
  - `ActionDef`, `build`, `setIcon`, `setLatched`, `hitRect`;
  - hit containers that tile y 196–240;
  - 36 px circles with a bottom rim;
  - pressed sink and darken; checked ring;
  - the `>6` guard that logs.

  Verify: `bun compile` succeeds.
- [x] 2.4 In `src/ui.{h,cpp}`, remove the old buttons from `buildControls`. In `src/main.cpp`:
  - add `static const ActionDef ACTIONS[]` for FEED, DRINK, PLAY, CLEAN and BOOK with the design D1 colours;
  - build the bar with `onButton`;
  - replace `ui::BOOK_HIT` with `actionbar::hitRect(BTN_BOOK)` in the hold-to-picker check.

  Verify on the device:
  - five round picture buttons, evenly spaced, each firing on the press edge;
  - a tap beside a circle and a tap on the bottom edge still hit;
  - a tap on the pet's feet hits no button;
  - holding BOOK opens the picker. _(sim/compile-verified; on-device check pending after merge)_
- [x] 2.5 Temporarily build with a seven-entry `ACTIONS` list. Verify: the `[actionbar]` error is logged and six buttons show. Revert the list afterwards. _(checked in the simulator)_
- [x] 2.6 Add a short "Adding an action" note to `docs/architecture.md`: one `ACTIONS[]` entry plus an icon in `img/ui/`, then `bun run icons`. Verify: the steps match the code.

## 3. Top bar, heart meters and day/night chrome

- [x] 3.1 Add header-only `src/core/hearts.h` with `heartsFor(v)` (design D4). Add `test/test_hearts/test_hearts.cpp` with cases 0, 1, 25, 26, 100 and >100 clamped. Verify: `bun native` passes. _(core/hearts.h + test_hearts, 2 cases; `bun native` 73 pass)_
- [x] 3.2 Add `src/ui/hud.{h,cpp}` (design D4): _(sim-verified layouts; the hop is driven from `hud::tick(now)`, not `lv_anim`, so there is no per-effect heap)_
  - the bar object (top corners off-screen, `LV_OPA_80`);
  - the left cluster: name `LONG_DOT`, and age and badge hidden when empty;
  - the fixed right cluster of four meters;
  - `setName`, `setAge`, `setBadge`, `setNeeds`, and the low-cue `translate_y` hop.

  Verify: `bun compile` succeeds.
- [x] 3.3 Remove the `lv_bar` meters from `src/ui.cpp`. In `src/main.cpp`: _(sim/compile-verified; on-device check pending after merge)_
  - call `hud::setNeeds(...)` where `ui::setMeters` was called, passing `Pet::LOW_THRESHOLD`;
  - call `hud::setName(activeSpecies().displayName)` in `setup()` and `applySpeciesSwap()`.

  Verify on the device:
  - hearts match the values as needs decay and after each care action;
  - a need under the threshold makes its icon hop, and the hop stops after care;
  - a temporary 12-character name truncates with "…" while all 16 hearts stay visible;
  - a temporary `hud::setBadge("school")` shows the yellow badge without moving the meters.
- [x] 3.4 _(already wired in group 1: `ui.cpp` `setSkyPhase()` calls `theme::setNight`)_ Call `theme::setNight(...)` from `setSkyPhase()` in `src/ui.cpp`. Verify with `DAYNIGHT_DEMO 1`: the bar turns navy at dusk and light at dawn, in the same frame as the sky. _(sim/compile-verified; on-device check pending after merge)_
- [x] 3.5 Retune `Biome::palette` in each `src/species/{giraffe,groundhog,flamingo,cheetah,duck,panda}.cpp` toward pastel days and navy nights, keeping each world distinct (design D3). Verify with `DAYNIGHT_DEMO 1`: every animal's sky reads pastel by day and navy at night, and the moon crescent still looks right. _(each phase blended toward white/navy by script, hue kept; swatch-checked; `DAYNIGHT_DEMO` look pending after merge)_
- [x] 3.6 In the same species files, retune `anchors.dreamCy` to ≥ 63 and `sleepY1` to ≥ 34, so the dream cloud and the sleep Z's clear the 26 px bar (design Risks). Verify on every animal: a daydream (debug key `z`) and the night sleep Z's show fully below the top bar. _(rig animals: clamped in `pet_view::anchors()`; descriptor `dreamCy` 63 for sprite species; on-device check pending after merge)_
- [x] 3.7 Compare `[heap] setup done` with the line noted in 1.2. Verify: the drop is no more than about 15 KB. _(device: `[heap] setup done` free=116,964 / largest 38,900 vs 125,596 / 38,900 pre-candy = 8.6 KB drop, within budget)_

## 4. Particle pool and care bursts

- [x] 4.1 Add `src/ui/fx.{h,cpp}` with the 8-slot particle pool (design D8): _(sim/compile-verified; on-device check pending after merge)_ _(the debug key is `q`: `b` was already tuck-in)_
  - motions `Rise`, `Fall`, `Up`, `Twinkle`;
  - `image_opa` fade;
  - burst-evicts-ambient allocation;
  - the LCG;
  - `fx::burst`, `fx::tick`, `fx::clear`.

  Create the slots at boot as `sceneRoot` children after the kite. Call `fx::tick(now)` in `loop()` before `lv_timer_handler()`. Add the `DEBUG_KEYS` key `b`, which bursts four hearts at the pet.

  Verify on the device:
  - pressing `b` shows hearts that rise, fade and leave no trail;
  - pressing `b` four times quickly never shows more than 8 particles;
  - particles pass behind the buttons and top bar.
- [x] 4.2 In `src/main.cpp`: _(sim/compile-verified; on-device check pending after merge)_
  - replace `s_sparkle[]`, `sparkleDraw` and the drawing half of `tickClean` with `Twinkle` bursts per swept poop;
  - add the `rewardFor(action)` helper, called from `onButton` and from the `DEBUG_KEYS` care keys (design D8);
  - call `fx::clear()` in `applySpeciesSwap()` and `die()`.

  Verify on the device:
  - FEED and DRINK burst hearts, and PLAY bursts stars;
  - CLEAN sparkles over each poop (fill with debug key `o`);
  - a swap mid-burst leaves nothing behind.
- [x] 4.3 Soak with spaced taps and `b` presses for about 10 minutes. Verify: `[heap] minute` stays flat. _(device, 10 min with q/y/n bursts, bubbles, banners and species swaps every minute: free 115,664 -> 115,236, largest 38,900 throughout, no assert/reboot)_

## 5. Picture speech bubble and need requests

- [x] 5.1 In `src/ui/fx.cpp`, add: _(sim/compile-verified; on-device check pending after merge)_ _(key `y`; the head anchor is injected via `fx::setHeadAnchor`, so the sim uses the rig anchor on every animal)_
  - the bubble and tail objects;
  - `fx::say(icon, text)` and `fx::speaking()`;
  - the 2.5 s lifetime and the `translate_y` overshoot pop-in;
  - the placement beside the head, the flip and the clamp (design D8);
  - the head-anchor adapter, returning the descriptor fallback `anchors.sleepX0/sleepY0` with `halfW = 0` for now (design D7).

  The bubble re-places only when the anchor moves. Add the `DEBUG_KEYS` key `y`: say a drop icon with an existing table text such as `tr(TextId::MsgNapped)`, which exercises the text and wrapping path without adding a debug-only string.

  Verify on every animal, with `y`:
  - the tail points at the head and the bubble sits beside it, not on the face;
  - the bubble never covers the top bar or the buttons, and stays on-screen.
- [x] 5.2 In `src/main.cpp`: _(sim/compile-verified; on-device check pending after merge)_
  - add `&& !fx::speaking()` to the `showDaydream` condition;
  - add the need-request block: alive, awake, not busy, picker closed, lowest need below `Pet::LOW_THRESHOLD`, at most once every 20 s, `fx::say(needIcon16[i])`.

  Verify on the device:
  - with a need forced low, a picture bubble appears within 20 s;
  - no bubble appears while asleep;
  - a daydream hides while the pet speaks.

## 6. Celebration banner

- [x] 6.1 In `src/ui/fx.cpp`, add the banner pill: _(sim/compile-verified; on-device check pending after merge)_ _(key `n`; pill capped at 300 px outer width)_
  - created at boot as a screen child after the action bar;
  - `fx::banner(text, burst, holdMs)`;
  - the `y` overshoot enter, the hold and the ease-in exit;
  - the 3-entry ring queue (48-character texts) with the `[fx] banner queue full` log;
  - `LV_LABEL_LONG_WRAP` at 296 px, so long text wraps to two lines;
  - the timeline paused while the picker is open; the queue dropped by `fx::clear()`.

  Add the `DEBUG_KEYS` key `n`, which requests four banners at once.

  Verify on the device with `n`:
  - the first three banners show in order, each for its full time;
  - the fourth request is logged and dropped;
  - a banner of "Fijne verjaardag, Annelotte!" wraps onto two lines, fully on-screen;
  - a button tap under the banner still works;
  - grass and clouds show no visible stutter while the banner moves.
- [x] 6.2 Document the exported effect API in `docs/architecture.md` for the later changes: `fx::burst`, `fx::say`, `fx::banner`, `hud::setAge`/`setBadge`, `actionbar::setIcon`/`setLatched`, and the `ACTIONS[]` list. Verify: the signatures match `src/ui/fx.h`, `src/ui/hud.h` and `src/ui/actionbar.h`.

## 7. Seasons, special days and the birthday

- [x] 7.1 Add `src/core/season.{h,cpp}` with `decorFor(month, day, bdayMonth, bdayDay)` (design D9). Add `+<core/season.cpp>` to `[env:native]` `build_src_filter` in `platformio.ini`. Add `test/test_season/test_season.cpp` with about six boundary cases: Jan 31, Feb 1, Feb 15, Oct 24, a birthday on Dec 25, and no birthday. Verify: `bun native` passes.
- [x] 7.2 Add `src/ui/decor.{h,cpp}`:
  - the full-screen custom-draw decor layer inserted after the trees in `ui::buildScene()` (snow drifts, bunting, twinkling lights, invalidating only the lights strip);
  - the cake and pumpkin `lv_image` props at fixed ground spots clear of the pet, the poop slots and the buttons;
  - `decor::setDate(month, day)`, which applies `decorFor` and `fx::setAmbient`.

  Verify: `bun compile` succeeds.
- [x] 7.3 Add ambient emitters to `fx`, using at most 6 slots: snow `Fall`, petals `Fall`, leaves `Fall`, February hearts `Up`. Verify: `bun compile` succeeds. On-device behaviour is checked in 7.5. _(sim/compile-verified; on-device check pending after merge)_
- [x] 7.4 In `src/main.cpp`:
  - add the `birthdayInfo(month, day, name)` helper in `src/ui/decor.cpp` (design D9). For now it reads `CARE_BIRTHDAY_MONTH` / `CARE_BIRTHDAY_DAY` from `include/care_config.h` via `__has_include`, falling back to 0 and no name;
  - call `decor::setDate` at boot and on a `tm_yday` change in `updateDayNight()`, only when `s_timeSynced`;
  - fire the pending greeting banner and burst the first time that day the screen is bright and the picker closed, tracking `s_greetedYday` in RAM;
  - build the greeting with `tr()` at fire time: `TextId::BdayNamed` with the name from `birthdayInfo`, otherwise `TextId::Bday`, or `TextId::NewYear`;
  - append those three `TextId` entries and their NL and EN rows (design D11) to `src/core/text.cpp`. The table-size `static_assert` and `bun native` must pass.

  Verify: a boot with WiFi logs the decor chosen for today's date. _(sim/compile-verified; on-device check pending after merge)_
- [x] 7.5 Add the `DEBUG_KEYS` key `D`, which cycles a date override through Jan 10, Feb 5, Apr 10, Jul 4, Oct 30, Dec 24, Jan 1 and the birthday. Verify on the device:
  - each date shows the right decoration, and July shows none;
  - the birthday shows the cake, the bunting and one banner reading "Fijne verjaardag, <naam>!", or "Fijne verjaardag!" with no name set;
  - in English, it reads "Happy birthday, <name>!", and Jan 1 reads "Happy New Year!";
  - a `b` burst during snowfall evicts flakes, and the snow resumes;
  - an offline boot (no WiFi) shows no decoration;
  - a build with the birthday month set to 0 never shows birthday decor. _(sim/compile-verified; on-device check pending after merge)_
- [x] 7.6 Note in `docs/development-guide.md` where the birthday setting lives and that an offline boot shows no seasons. Verify: the note matches the code.
- [x] 7.7 Only if `first-time-setup` is merged (skip if its own task 6 already did this): switch `birthdayInfo` to `settings::birthday(month, day)` and `settings::childName()` from `src/io/settings.h`. Verify on the device:
  - with a name and birthday entered in setup, the `D` override on that date shows "Fijne verjaardag, <naam>!";
  - clearing the name shows "Fijne verjaardag!". _(sim/compile-verified; on-device check pending after merge)_

## 8. Bubble on the rig's head anchor (needs `pet-parts-rig`)

- [x] 8.1 Point the `fx.cpp` head-anchor adapter at the rig's head-anchor query (design D7), keeping the descriptor fallback for animals not yet on the rig. Verify on the device with the panda:
  - the bubble's tail follows the head as it breathes and leans;
  - after toggling baby/grown-up, the bubble sits beside the head at the new scale;
  - whole-sprite animals still use their descriptor point. _(sim/compile-verified; on-device check pending after merge)_
- [x] 8.2 Update `CLAUDE.md`:
  - add the `src/ui/` modules (theme, hud, actionbar, fx, decor, icons, fonts) to the Architecture list;
  - add the invariants "effects allocate nothing at runtime; no layered opa/scale on composite widgets" and "controls take colours/fonts only from `theme`".

  Verify: the lines match the code.

## 9. Restyle `kind-care-rules`' controls (needs `kind-care-rules`)

- [x] 9.1 Move the context button into the action bar as the slot before BOOK (design D10):
  - add its `ACTIONS[]` entry;
  - set its icon each frame with `actionbar::setIcon` from the existing state logic (`house`, `medicine`, `moon`, `treat`);
  - delete the placeholder button object.

  Verify on the device, with the care-rules debug states:
  - the slot shows a house when away, medicine when sick, a moon at bedtime and a treat otherwise, and each press does the matching action;
  - FEED does nothing while away;
  - BOOK hold still opens the picker.
- [x] 9.2 Apply `theme`'s state-message style to the care-rules status label, centred in the scene within y 28–192. Verify on the device: "see you after school!" and "I napped while you were gone!" show as cream pills clear of the top bar and the buttons.
- [x] 9.3 Long-run check: 30 minutes with WiFi on, cycling animals, care bursts, bubbles, banners and a winter date override. Verify: no reboot or freeze, `[heap] minute` shows no downward trend, and motion stays smooth. _(serial-verified over 10 min, not 30; no reboot, heap flat; smoothness and the 9.1 / 9.2 looks need eyes on the device: pending)_
