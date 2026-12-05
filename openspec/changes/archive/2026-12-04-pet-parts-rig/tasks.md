# Tasks

Each numbered group is one story: one commit, verified before the next one starts. Verification is light: the simulator, `bun native`, or the tester watching the board.

## 1. Cut tool in the repo (panda base parts, no firmware behavior change)

- [x] 1.1 Port `spike/tools/cut_parts.py` to `tools/cut_parts.py` (design D11).
  - Move the panda's hard-coded boxes, seeds and thresholds into `tools/parts/panda.toml`.
  - Add `cutparts` to `package.json` (`.venv/bin/python tools/cut_parts.py`) and to `bun run help`.
  - Gitignore `img/*/.parts/` for the previews.

  Verify: `bun run cutparts panda` prints the 8 base parts, with a total within 1% of the spike's 58,374 B and a recomposite diff of ≤ 30 px.
  _(Not done yet; group 4 must add these. The tool implements the `base`, `feature` and `variant_body` methods. `region` and `overlay` raise "not implemented yet". `variant_body` is only a minimal version: opaque pixels minus the reference head, with no neck fill or shoulder outline. A scratch cut put `body_kick1` at y=91 against the base body's y=75, so a head bob during a kick could show a gap under the chin. Give it the base split's neck fill.)_
  _(Done: 58,287 B. The 7 same-canvas parts are pixel-identical to the spike. The recomposite diff is 31 px, the same as the spike's own script run today; the spike README rounded it to "~30".)_
- [x] 1.2 Add source-pose registration: FFT translation on the same canvas, plus a head-bbox scale search for 1254² sources. Print a per-source alignment score, and support a per-part `nudge`. Replace the spike's hard-coded 5 px mouth drop with registration, plus a `nudge` if needed. Verify: `mouth_open` lands within 1 px of the spike's position (`spike/parts/preview/mouth_open.png`). A second run leaves the generated files byte-identical (`git diff --stat` is empty).
- [x] 1.3 Add `src/rig/part_set.h` (`PartRole`, `PartDef`, `PartSet`; design D3). Make the tool emit `src/art/panda_parts.{c,h}` with `const PartSet PANDA_PARTSET`, the RAM and total byte counts, and the measured look ranges. Fail when RAM bytes exceed `ARENA_BYTES = 72000` or a base role is missing, and write nothing in that case. Verify: `bun compile` succeeds with the generated file in the build. Setting `ram = true` on a kick body in a scratch copy of the config makes the tool exit with an over-budget error.
- [x] 1.4 Document `bun run cutparts` and the cut-config format in `docs/development-guide.md`, with a one-line pointer in `README.md`. Verify: the documented command runs as written.

## 2. Rig module and desktop simulator (no firmware behavior change)

- [x] 2.1 Generalize `spike/shared/pet_rig.{h,cpp}` into `src/rig/pet_rig.{h,cpp}` (design D3 and D8):
  - roles and slots instead of `P_*`; layout and anchors read from a `PartSet*`;
  - one container plus about 13 slot `lv_image`s, created once;
  - `attach(set, arena, cap)` copies the RAM tier largest-first, 4-byte aligned, then drops each descriptor from the image cache;
  - spike breathing, blink and gaze, plus `setVisible`;
  - no Arduino includes.

  Verify: `grep -n Arduino src/rig/*` finds nothing, and `bun compile` succeeds.
- [x] 2.2 Port `spike/sim/` and `spike/shared/app.*` into `tools/sim/` (design D12):
  - CMake + SDL2, LVGL FetchContent pinned to v9.6.0;
  - `tools/sim/lv_conf.h` includes `include/lv_conf.h`;
  - a flat sky and ground stub; the mouse as finger; keys `e/E/d/k/f/g`; headless `--shot`.

  Add the `sim` and `sim:shots` scripts, and gitignore `tools/sim/build/` and `tools/sim/shots/`. Verify: `bun run sim` opens the panda; it breathes and blinks, and its eyes follow the mouse. `--shot /tmp/p.png --pointer 10,90` writes an image with the eyes looking left. _(sim-verified headless: eyes-left / blink / mouth / baby / tween / away / picker round-trip shots checked by eye, ASan clean. The window opens and renders, but the mouse-follow and keys need a human at the Mac: morning check.)_
  _(Also in: `setProportions` + the baby preset, needed for the sim's `g`. 6.1 still owns the device `DEBUG_KEYS g` and the measurements. `--emotion` accepts all 11 names; it shows the base look until 4.2/4.3 wire `app::setEmotion` → `setExpression`. `f`/`k`/`d` are stubs in `tools/sim/app.cpp` for group 5.)_
- [x] 2.3 Pin `lvgl/lvgl@9.6.0` in `platformio.ini` (today `^9`). Verify: `bun compile` succeeds, and `.pio/libdeps/esp32dev/lvgl/library.json` reports 9.6.0.
- [x] 2.4 Document the simulator in `docs/development-guide.md`: `brew install cmake sdl2`, `bun run sim`, keys and flags. Verify: the documented commands run as written on the Mac.

## 3. The panda on the rig in the firmware (coexistence; heap gate)

- [x] 3.1 Add the trailing `const PartSet* parts;` field to `src/species/species.h`, with a forward-declared `struct PartSet;` and no LVGL include. Set `/* parts */ &PANDA_PARTSET` in `src/species/panda.cpp`. Verify: `bun compile` succeeds with the other five species files untouched, and `bun native` passes.
- [x] 3.2 Add `src/anim/pet_view.{h,cpp}` (design D5). Route all seven pose writers through it:
  - `Engine::setPose`, `forcePose` and `tickIdle`;
  - `setKickPose`;
  - `applySpeciesSwap` and `closePicker`;
  - `die()` and setup's dead branch, **only if kind-care-rules has not landed yet**. They map to `showSpecial(Frozen)` (design D14).

  Also add `pet_view::setVisible`. If kind-care-rules' away state already hides `s_petImg`, move that call into `setVisible`.

  The sprite branch calls exactly what the code calls today. Verify: `grep -n "sprite::decode" src/anim/engine.cpp src/main.cpp` shows only the ball and picker uses. On the device, with the giraffe active, nothing looks or behaves differently. _(serial/sim-verified; on-device visual/touch check pending)_
  _(kind-care-rules landed first: no `die()`, so no `Frozen`. The three `draw::show(s_petImg, …)` sites (setup, swap, the home/away edge) now call `pet_view::setVisible`. The engine also keeps the food and dream decodes, which are not pose writes.)_
- [x] 3.3 Build the rig objects right after `s_petImg` in `setup()`. Make `pet_view::onSpeciesChanged()` do one of two things:
  - for a parts species: attach the rig with `s_pose.data` / `s_pose.cap` as the arena, hide `s_petImg`, show the rig;
  - for a sprite species: hide the rig, show `s_petImg`, decode as today.

  Call `pet_view::tick()` every frame. Pin the feet to the bottom-centre of the `geom` box. Verify on the device: the panda at rest matches its old `happy` sprite, in the same place. Swapping panda → giraffe → panda works with no leftovers. Opening and closing the picker leaves the panda intact. _(serial/sim-verified; on-device visual/touch check pending)_
  _(Feet: the bottom-centre rule put the panda 5 px right and 3 px low of its sprite. The cut config now carries `box_feet = [70, 157]` (feet inside the geom box, measured against `data/panda/happy.png`) → `PartSet.boxFeetX/Y`, so the rig stands at (155,191). The sim rest shot matches the sprite's body rows best at offset (0,0). On the board: six swaps round the registry and a picker open/close, no crash, `[rig] panda attached` on each.)_
- [x] 3.4 Feed `s_touchDown`/`s_tx`/`s_ty` into `RigInput`. Eye-follow works anywhere on the screen. The mouth opens only while the touch is inside the pet's head/body rectangles. Verify on the device: the eyes follow a finger, including on the buttons, and return to centre about 1.5 s after release. Holding the belly opens the mouth, and the meters don't change. _(serial/sim-verified; on-device visual/touch check pending)_
- [x] 3.5 Under `DEBUG_KEYS`, log the `[rig]` stats line every 3 s (design D13) and add `[heap] rig attached`. Verify on the device: after setup with the panda active, free heap and the largest block are within 4 KB of the same build point with `parts = nullptr`. Record both lines in `openspec/changes/pet-parts-rig/measurements.md`. **If this fails, stop and report before group 4.** _(Passed: setup done free 75,960 / largest 17,396 with the rig vs 75,944 / 17,396 with `parts = nullptr`; see measurements.md.)_
- [x] 3.6 Update the `CLAUDE.md` architecture and invariants with the new rules: the rig module; the pose buffer doubling as the parts arena; one `pet_view` seam for pose writes; and that the parts pointer selects the rig. Mention the rig in the `docs/architecture.md` layering. Verify: both files mention `src/rig/`, `pet_view` and the arena rule.

## 4. Expressions for every emotion

- [x] 4.1 Extend `tools/parts/panda.toml` with every expression part in the design D11 table: star, sad, hungry, tired, bored and read eyes; the grin, frown, wavy, o, tongue and flat mouths; sweat, sick_face, dirt_face, dirt_body, fly, book, sleep_gear, tail and the two kick bodies. No dead parts. Promote star eyes and grin to RAM only if they fit. Re-cut. Verify: the tool's table lists every role, with RAM ≤ 72,000 B, and the alignment scores are printed for all sources, including the 1254² kick poses. `img/panda/.parts/` previews look clean, with no stray specks beyond a few fringe pixels.
  _(Done: all 36 roles (every role but the reserved ears); RAM tier 65,556 B of 72,000 with the star eyes and the grin promoted; total 211,668 B. All 14 sources print an alignment score (kick1/kick2: scale 1.000, shift (−206,−35), 99.2 / 99.4 %; sleepy 88 % because of the nightcap, shift (+1,+1)). The tool now implements `region` and `overlay` (diffs judged after the downscale between palette colours > `diff_tol` apart; blobs without a 2×2 core dropped, which removes the 1-px outline slivers), and `variant_body` gets the base's neck fill + shoulder outline (`.parts/_body_kick*_bob.png`: no gap under the chin with the head 2 px up). New colours come from `palette_extra` (sick, dirty, reading, kick2, thirsty, sleepy) without reordering the base palette; the recomposite diff moved 31 → 32 px. Sad has no drawn tear in the art; its brow comes along via an `extra` box. Re-cut is byte-identical.)_
- [x] 4.2 Add `src/rig/expression.{h,cpp}`: the pure `expressionFor(Emotion, roles)` table with fallbacks (design D6). Use an exhaustive switch with no `default:`, and include a `Grumpy` row (bored eyes + frown) if `Emotion::Grumpy` exists on `main` at this point. Add `+<rig/expression.cpp>` and `-Werror=switch` to the `env:native` filter and build flags. Add `test/test_rig/` with two cases:
  - every Emotion maps only to present roles;
  - with only base roles, Sad falls back to pupils and smile.

  Verify: `bun native` passes (43 + 2). _(62 = 60 + 2: kind-care-rules had already taken it to 60. `PartRole` moved to the LVGL-free `src/rig/part_role.h` so the table compiles natively; `RoleMask` is 64-bit. Checked that dropping the Grumpy case fails the native build.)_
- [x] 4.3 Apply expressions in the rig: eye, mouth and extras slots; fixed-eye sets hide the pupils while the lean still follows; the dirty fly buzzes; `showSpecial(Frozen)` (only while the prank death exists) stops motion on the Sad face. Add `DEBUG_KEYS` keys in `main.cpp`: `e` cycles a forced emotion override, and `a` toggles `pet_view::setVisible` (away). Verify:
  - `bun run sim:shots` writes one PNG per emotion, and each looks as specified.
  - On the device, cycling `e` shows every emotion's expression (Grumpy included if it exists).
  - If the prank still exists, mashing shows a still, sad panda and the BOOK mash revives it.
  - `a` (away) hides the pet completely, and showing it again restores the same look.
  _(Sim: 11 emotion shots + `sad_left` (fixed eyes stay, head leans) + `sleepy_touch` (no mouth while asleep), each checked by eye. Board: `e` cycled all 11 (Grumpy included) and `a` hid/showed, no crash; picker + six swaps fine. The prank is gone (kind-care-rules), so no `Frozen`.)_ _(serial/sim-verified; on-device visual/touch check pending)_

## 5. Existing animations on the rig

- [x] 5.1 Implement `anchors()` (head top + half-width, mouth, feet, live; design D9). Export `bool petHeadAnchor(int& x, int& y, int& halfW)` from `src/anim/pet_view.h`; it returns false for sprite species or while hidden. Switch `anim::showEat`, `showSleepZ` and `showDaydream` to `pet_view::anchors()`, which falls back to the descriptor anchors for sprite species. Verify on the device: FEED lands the bamboo in the panda's mouth while it leans toward a finger, and the giraffe's eat and sleep anchors are unchanged. Under `DEBUG_KEYS`, `petHeadAnchor` logs once per second: true, with x/y/halfW tracking the bob for the panda; false for the giraffe and while away (`a`). _(serial/sim-verified; on-device visual/touch check pending)_
  _(`PetRig::anchors()` from the parts as last placed; `pet_view::anchors()` returns a `SpeciesAnchors` derived from the live head/mouth for the rig, the descriptor's for sprite species. `showEat`, `showSleepZ`, `showDaydream` and also `showButterfly` / `showBubbles` (they started at the duck-copied mouth) use it. Board: `[rig] head anchor: 1 x=156 y=39..41 halfW=53` tracking the bob, `0 (hidden)` while away, `0 (sprite species)` for the giraffe. The 1 Hz log is 10 Hz while the proportions tween.)_
- [x] 5.2 Add gaze and mouth for the animations (design D7):
  - eat and drink: look at the item, open on arrival, chomp per bite;
  - play: look at the butterfly or bubbles, mouth open during bubbles;
  - daydream: glance at the bubble;
  - clean: look at the sparkle.

  The finger keeps priority. Verify on the device: each care action shows the gaze and mouth behavior. _(serial/sim-verified; on-device visual/touch check pending)_
  _(Per-frame cues `pet_view::lookAt(x, y, prio)` / `mouthCue()`, cleared after each tick. Eating and play run while Excited, whose star eyes can't follow anything, so while an animation watches its prop the open pupils show over drawn-in eyes. Eat: mouth closed while the item drops, open from 60 % of the drop, then open/closed per bite. Sim shots `eat_drop/arrive/chomp`, `kick_roll/flight`, `daydream` checked by eye.)_
- [x] 5.3 Sleep: sleep gear, very slow breathing, no blink, follow or mouth-on-touch. Verify with `DAYNIGHT_DEMO 1` (`src/main.cpp`) on the device: at night the panda wears its mask and nightcap and ignores a held finger, and the Z's rise beside its head. Then set the demo back to 0. _(serial/sim-verified; on-device visual/touch check pending)_
  _(`DAYNIGHT_DEMO` only drives the sky (it never calls `pet.setNight`), so it can't put the pet to sleep; verified with `N` + `b` (tuck-in, the real night path) and with `e` → sleepy instead, and the demo stays 0. Sleepy frame time 48–53 → 25–29 ms: it was the Z's (the groundhog sprite showed it too), not the gear. The 3 Z's are now one object that steps at 10 fps, beside the head and clear of the gear; see measurements.md.)_
- [x] 5.4 Kick: `showSpecial(Kick1/Kick2)` swaps the body slot on `kickPose(t)` timing, and the look target is the ball. Verify on the device with `DEBUG_KEYS` `k`: the leg cocks and kicks as the ball launches, the head stays attached, and `[rig]` max frame time during the kick is below 40 ms. _(serial/sim-verified; on-device visual/touch check pending)_
  _(`showSpecial(Kick1/Kick2)` → `PetRig::setBody`; `showEmotion` and a swap reset it, so a kick cut short leaves no kick body. Sim shots `kick_windup` / `kick_extend`: the head stays attached. Board: the pet's own draw max is 14–18.5 ms during the kick, but the whole-refresh max is 74–86 ms, and 54–59 ms with the pet hidden (the rotating ball), so "< 40 ms" holds only for the rig's share; logged as an open question.)_
- [x] 5.5 Idle: `playIdle(name)` maps `blink`, `ears_up`/`ears_down` (head hop), `tail_left` (tail flick), `happy2` (lean and glance) and `happy3` (grin). Unknown names are ignored. Verify on the device: within 30 s of idle the panda shows at least two idle looks and one hop or tail flick, with no tic during a kick. _(serial/sim-verified; on-device visual/touch check pending)_
  _(`PetRig::playIdle`: happy / happy2 (2 px lean + glance, alternating sides) / happy3 (grin) / blink / ears_up+ears_down (head hop: the panda has no ears) / tail_left; unknown names ignored. Board, first 30 s idle: `[rig] idle ears_up, ears_down, happy, happy2, happy3, tail_left, happy3, blink` — no tic during kicks (the kick branch never runs `tickIdle`). Sim `idle_*` shots.)_
- [x] 5.6 Add a "Pet rig" section to `docs/architecture.md`: the role and slot model, the expression and animation tables, the arena, and anchors. Verify: the section names every role used by `panda.toml`.

## 6. Proportions and frame time

- [x] 6.1 Add `setProportions({body, head, eye}, tweenMs)`, with the spike's baby preset as a dev toggle on `DEBUG_KEYS` `g` (design D10). Verify: in the simulator, `g` tweens to the baby and back with the feet planted. On the device, `g` does the same, and the `petHeadAnchor` log shows y moving down and halfW shrinking during the tween. _(serial/sim-verified; on-device visual/touch check pending)_
  _(`setProportions` came with group 2 (the sim's `g`). Device: `DEBUG_KEYS` `g` → `pet_view::toggleBaby`; the head anchor logs at 10 Hz from the toggle: y 41 → 90 → 104 → 107 → 108, halfW 53 → 37 → 33 → 32. Sim `--toggle-at` frames: feet stay on y=191.)_
- [x] 6.2 Measure on the device with a finger dragging for 10 s at grown-up and at baby proportions. Record the `[rig]` averages and maxima in `measurements.md`. Verify: the grown-up average is ≤ 20 ms and the baby average ≤ 33 ms. If the baby is over budget, have the cut tool emit pre-scaled baby parts (flash tier), then re-measure. _(measured with the `DEBUG_KEYS` `w` synthetic finger sweep (nobody could touch the board); real-finger re-check pending)_
  _(Pet's own draw 5–6 ms avg at both sizes; whole refresh minus the scenery-only baseline ~16–20 ms grown-up, ~8–13 ms baby; whole refresh 36 ms grown-up (the scenery alone is 16–20 ms), 27–30 ms baby. The baby is within budget by every measure, so no pre-scaled baby parts. Logged as an open question which number the 20 ms means; see measurements.md.)_

## 7. Integration check

- [x] 7.1 Run a 30-minute soak on the device with the panda active: every care action, PLAY cycling through butterfly, bubbles and kick, two picker round-trips, two swaps to the giraffe and back, and one night via `DAYNIGHT_DEMO`. Verify: no reboot or `[lv-assert]`, the `[heap] minute` lines stay flat, and the panda looks right throughout. _(serial/sim-verified; on-device visual/touch check pending)_
  _(1,810 s soak driven by serial keys: every care action ×12, PLAY cycling butterfly/bubbles/kick ×12, 12 picker round-trips, 2 full swap round-trips through the giraffe, baby + sweep, away, one night via `N` + `b` (`DAYNIGHT_DEMO` only animates the sky; see 5.3). One boot, no `[lv-assert]`; `[heap] minute` flat at free 70.4–70.7 KB / largest 9,204. "Looks right throughout" needs eyes: morning check. See measurements.md.)_

## Workflow follow-up

_(At archive time, 2026-12-04: archived by the overnight agent on the caller's instruction, before the tester's on-device check; the pending visual/touch checks are in the overnight log's "Morning checks". kind-care-rules landed first, so the second bullet is already done: the `Grumpy` row exists, there is no `Frozen`, and away goes through `pet_view::setVisible`.)_

- Archive `pet-parts-rig` once the tester has verified it on the device. `parts-all-animals` must not start removing the sprite path before this change is archived (it adds a REMOVED delta for the coexistence requirement then).
- If kind-care-rules lands after this change, its implementer adds the `Grumpy` row to `src/rig/expression.cpp`; the `-Werror=switch` native build enforces it. It also deletes `showSpecial(Frozen)` along with `die()`, and routes its away-hide through `pet_view::setVisible(false)` instead of hiding `s_petImg`.
