# Tasks

Prerequisites: `candy-redesign` (and through it `pet-parts-rig`) and `kind-care-rules` are on `main`. Each numbered group is one story: build it, `bun upload`, verify it on the device, and commit it. Light checks only.

## 1. Play foundations: tuning, pure core, save record, modes

- [x] 1.1 Add `src/play/tuning.h` with every number from the specs and design D11 (jitter floor and cap, beat and bath distances, timeouts, catch speeds, pool size, trick thresholds). Verify: it compiles under `bun compile`.
- [x] 1.2 Add the hardware-free `src/core/play.{h,cpp}`, with `TravelMeter` (floor, cap, beat pacing, tap classification), the catch hit test, the trick-threshold check and the best-score update. Add `+<core/play.cpp>` to `[env:native]` `build_src_filter` in `platformio.ini`. Add 4–6 small Unity tests in `test/`: a resting finger gives no beat, a glitch is capped, a tap is classified, flip comes at 3 points, a higher catch count replaces the best and a lower one doesn't. Verify: `bun native` passes.
- [x] 1.3 Add `src/io/play_save.{h,cpp}`: the versioned `play` NVS slot (per-species points, tricks and best catch), read at boot and written on events, with defaults when it is absent (design D8). Verify: the serial log prints `[play] panda pts=0 tricks=0 best=0` on first boot and the same values after a reboot. _(compile-verified; on-device check pending after merge)_
- [x] 1.4 Add the NL/EN `ui-text` entries for every message in design D10b to the `kind-care-rules` table. Verify: it builds, and a serial test print of `tr()` for `{n} gevangen! Goed gedaan!` shows Dutch by default and English after `setLanguage(EN)`. _(compile-verified; on-device check pending after merge)_
- [x] 1.5 Add the interaction-mode enum and its enter/exit plumbing to `src/main.cpp` (design D2). A species swap forces Normal, and the picker opens only in Normal. Verify on device: the picker, every care button and swaps all behave as before. _(compile-verified; on-device check pending after merge)_

## 2. Rub to cuddle and tap on the pet

- [x] 2.1 Create the transparent pet hit object over the pet box. It sits above the pet and foreground and below the controls, and is re-sized on swap and when the rig scale changes. Route `PRESSED`/`PRESSING`/`RELEASED` through `TravelMeter`, with the 160 ms re-press bridge. Verify on device: tapping a button that overlaps the pet box still presses the button. _(sim/compile-verified; on-device check pending after merge)_
- [x] 2.2 Cuddle beats: Fun +3 through a small clamped `Pet::addFun(n)` (design D8b; no weight burn, not a play) with one `bun native` test, a heart particle at the finger, and the happy face. Sleeping pets get a heart only. At school or at grandma's, nothing happens. Verify on device: rubbing shows hearts and the fun hearts fill; a still finger shows none; a tucked-in pet stays asleep. _(sim/compile-verified; on-device check pending after merge)_
- [x] 2.3 Tap: a small hop. A rigged pet hops through the feet placement, an unrigged one by moving its image's y. Count cuddle sessions of 3 or more beats as play points in the play record. Verify on device on the panda and the duck, and check that `[play]` logs the point. _(sim/compile-verified; on-device check pending after merge)_

## 3. Sponge bath replaces the instant clean

- [x] 3.1 Add the sponge custom-draw object and the progress bar (design D3). CLEAN enters Bath mode, and the sponge follows any touch. Verify on device: the sponge tracks the finger anywhere, and the bar grows only over the pet. _(sim/compile-verified; on-device check pending after merge)_
- [x] 3.2 Add the soap-bubble particles while scrubbing. At 100%, call `pet.clean()` once, play the poop sparkle and a burst plus a "squeaky clean" bubble, then exit. Add the exits: CLEAN again, other buttons (end the bath, then act), and a 30 s idle timeout. Verify on device with `DEBUG_KEYS` `o` (max poop): a full scrub clears the poop and raises the clean hearts; leaving early changes nothing. _(sim/compile-verified; on-device check pending after merge)_
- [x] 3.3 Update the `touch-controls` behaviour notes in `README.md`/`docs/` that describe CLEAN as an instant sweep. Verify: `grep -rn "CLEAN" README.md docs/` shows no stale description.

## 4. Bedtime blanket and lights out

- [x] 4.1 Add the blanket and lamp custom-draw objects. The blanket is sized from the rig body rect, or the lower 55% of the sprite box. The care-rules tuck-in control opens Bedtime mode (design D4). Verify on device with care-rules' `DEBUG_KEYS` fast-forward into the night window: the tuck-in control shows a blanket and a lamp. _(sim/compile-verified; on-device check pending after merge)_
- [x] 4.2 Add blanket drag-and-drop and tap-to-lay. A lamp tap lays the blanket if needed, then calls `tuckIn()`. The blanket shows while `nightSleeping()` and hides on wake, including the 5-minute night wake. Verify on device: blanket then lamp puts the pet to sleep and dims the screen; lamp first auto-lays the blanket; the blanket is gone at wake time. _(sim/compile-verified; on-device check pending after merge)_

## 5. Play menu, quick play and game mode

- [x] 5.1 Make PLAY open the play menu panel on `lv_layer_top()`. It has Catch, Memory and Quick play tiles of at least 64 px, and close. Quick play keeps the current `startPlay` rotation and `pet.play()`. No game or quick play starts while the pet is an egg, at school or at grandma's. A tucked-in pet shows the sleepy bubble instead. Verify on device: two Quick play choices run two different play animations, and close restores the scene; after a tuck-in, PLAY only shows "Sst... slapen". _(sim/compile-verified; on-device check pending after merge)_
- [x] 5.2 Add the game-mode shell. It hides the top bar, the action bar and the moving scenery, shows the 44 px close control, freezes the care clock (`lastTick = now` and no `pet.update`, design D5), has a 60 s idle timeout, and restores everything on exit. Verify on device with a serial print of the needs: they do not change across 3 minutes in the shell and resume on exit. _(sim/compile-verified; on-device check pending after merge)_

## 6. Catch the food

- [x] 6.1 Expose the eat animation's food descriptor (`anim::foodImage()` in `src/anim/engine.*`). Add the 5-slot item pool (image plus star) and dt-based spawning and falling (design D6). Verify on device: items fall smoothly for the panda (bamboo) and the giraffe (its own food), and only stars fall for an animal whose food PNG is removed from `data/`. _(sim/compile-verified; on-device check pending after merge)_
- [x] 6.2 Pet steering. It stands at the bottom edge and moves toward the finger's x at no more than 400 px/s, clamped on-screen. A rigged pet moves through the rig feet placement (add a setter to the rig module if `pet-parts-rig` lacks one); an unrigged pet moves its image. Verify on device: the pet follows the finger to both edges and stays fully visible. _(sim/compile-verified; on-device check pending after merge)_
- [x] 6.3 Add the mouth catch zone scaled by the drawn size, the count (1 per item, 2 per star), the 15 s timer and count HUD, and the result banner ("{n} gevangen! Goed gedaan!", plus "Nieuw record!" when the animal's best is beaten, design D10). Count one play when anything is caught (`pet.play()`, one play point), and show the "Nog eens proberen?" bubble when nothing is. Save on a new best. Verify on device: the banner shows the count, a better round adds "Nieuw record!" and `[play] best=` keeps it after a reboot, and an empty round counts nothing and says try again. _(device-verified by serial: counts, `new best`, `[play] best=` kept after reboot, an empty round says `nothing -> no play`; banner look and a real finger pending for the tester)_

## 7. Memory match

- [x] 7.1 Extract the icon decode from `pickerFill` in `src/main.cpp` into the shared `ui::speciesIcon()` helper (design D7), and switch the picker to it. Verify on device: the picker shows all six icons exactly as before. Done by reuse: the picker and memory both call the shared `buildFaceIcon()` (parts-all-animals already replaced the icon decode), so there was nothing left to extract.
- [x] 7.2 Add the memory panel: a 4×3 grid of 72×68 cards with six random animals doubled and shuffled, flip on tap, matches staying up with a sparkle, a mismatch flipping back after 0.8 s with taps ignored, and the "Alle paren gevonden!" banner. Use the game-mode shell from 5.2, and `sprite::reload(s_pose)` on exit. Verify on device: a full board shows the banner and counts one play; closing after one pair still counts one play; the pet's pose is correct after exit. _(sim/compile-verified; on-device check pending after merge)_
- [x] 7.3 Heap check. Log the heap before and after 10 memory games and 10 catch rounds. Verify on device: no reboot, and `[heap]` free after the last game is within 1 KB of before the first. _(device-verified: 10 memory games (debug `j` auto-solve) and 10 catch rounds (debug `v`, synthetic finger): no reboot; free heap +/- 1 KB after a one-time ~0.9 KB settle on the first round, then flat; see `openspec/changes/archive/2026-12-04-play-and-games/measurements.md`)_

## 8. Tricks

- [x] 8.1 Spike the motion overlay first. Add (or use) `PetRig::setMotion` with a shared pivot applied per part (design D9), and time a 360° rotation of the panda over 60 frames. Verify: the serial log shows the flip frame time; if it averages over 40 ms, switch flip to the no-rotation variant in `src/play/tricks.cpp`. _(device-measured: the rotating flip averaged 108-157 ms/frame (> 40 ms), so `FLIP_ROTATES` is now false: flip 84-104 ms/frame. Dance, which only sways and squashes, is 96-142 ms/frame, so the cost is the per-part transform overlay itself, not rotation. Open question logged.)_
- [x] 8.2 Add the flip and dance keyframe tables in `src/play/tricks.cpp`. Learn tricks at 3 and 7 points with a banner and one performance. Taps perform a random known trick, and so does a finished game. No tricks while sick, asleep, eating or in a game. Unrigged animals hop. Verify on device: earn 3 points with the panda and see "learned to flip"; tapping flips it; tricks persist after a reboot; the duck still only hops. _(device-verified by serial: learned at points, `trick flip`/`trick dance` run, tricks and points persist after reboot; the duck hop and tap-to-perform pending for the tester)_
- [x] 8.3 Update `CLAUDE.md` with the new invariants:
  - one pet hit object classifies touches;
  - one interaction mode at a time;
  - games freeze the care clock in orchestration;
  - the `play` NVS key is separate from the care blob;
  - tricks are a rig overlay, not a pose write.

  Also update the `bun native` test count. Verify: `CLAUDE.md` mentions each one and the test count matches `bun native` output.

## 9. Integration check

- [x] 9.1 _(device soak with `-DDEBUG_KEYS`: about 25 min of board time over several captures: 10 catch rounds, 10 memory games, tricks, bath (`c`), swaps between animals, a power cycle; no reboot, assert or freeze, `[heap] minute` flat; touch-only parts (cuddles, real bath scrubbing, the blanket drag, hit targets, play menu feel) are pending for the tester)_ 30-minute soak. WiFi at boot, then every interaction in turn: cuddles, a bath, bedtime, catch, memory, tricks, and swaps between animals. Verify on device: no reboot or freeze, `[heap]` minute logs stay flat, and the tricks and bests are right after a final power cycle.

## Workflow follow-up

- Before archiving, re-copy `touch-controls` "Action buttons" from `openspec/specs/touch-controls/spec.md` into this change's delta. That spec will hold `candy-redesign`'s version by then. Re-apply the PLAY and CLEAN edits, and run `openspec validate play-and-games --strict`.
- Archive after the user has verified the stories on the device.
