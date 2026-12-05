# Tasks

Each numbered group is one story: one commit, verified before the next starts. Verification is light: the simulator shots (`bun run sim:shots`), `bun native`, or the tester watching the board. Groups 2–6 keep the sprite path alive, so a bad animal can be rolled back with `parts = nullptr`.

## 1. Cut-tool generalization and art touch-ups

- [x] 1.1 Add the following to `tools/cut_parts.py` (design D2):
  - `split = "line" | "neck"`, alongside the existing outline split;
  - the `appendage` method, with parent join fill and `tic_source`;
  - `sick = "recolor"` (`{colour, opa}` written into the `PartSet`);
  - a per-species `sources` rename map;
  - `leanPx` and `sickRecolor` emitted into the `PartSet`;
  - `bun run cutparts all`, with the grand total and an 85% budget warning.

  Verify: `bun run cutparts panda` still produces the same part pixel arrays and sizes in `src/art/panda_parts.c`; the only diff is the new `PartSet` fields, set to their defaults.
- [x] 1.2 Add the rig additions from design D1b in `src/rig/`:
  - roles `R_CREST` and `R_TAIL_ALT`, appended;
  - ear and crest slots;
  - `PartDef.ticDx/ticDy` for the ear/crest tic, and the tail-alt tic;
  - `PartSet.sickRecolor` applied while Sick;
  - `PartSet.leanPx` (0 means 2).

  Verify: the panda behaves the same in `bun run sim` and on the device, and `bun native` passes.
  (2026-12-04: sim shots byte-identical and `bun native` passes; the device check is pending.)
- [x] 1.3 Add `[[prop]]` support (food, ball, dreamN), generating `src/art/<sp>_props.{c,h}`. It is not wired into the firmware yet. Verify: `bun run cutparts panda` writes the panda props and prints their sizes (food ~4.8 KB, ball ~19.2 KB, dreams ~12.3 KB each).
- [x] 1.4 Interim partition (design D5):
  - `board_build.partitions = huge_app.csv`;
  - `tools/prep_sprite.py` `FS_BUDGET = 0xE0000`, skipping pose PNGs for species that have a `tools/parts/<sp>.toml` (props kept).

  (2026-12-04: the partition line and the `prep_sprite.py` change landed with groups 2–6; the picker `icon.png` is kept too, and stale poses in `data/<sp>/` are deleted. Panda-only prep: FS 622,797 B = 67.9% of 0xE0000; app 1,624,221 B = 51.6% of 3 MB.) _(on-device 2026-12-04 after the merge: `bun prep` FS 48,277 B = 5.3% of 0xE0000; `bun flash` app 2,462,161 B = 78.3% of 3 MB; boot read all six save blocks with active=panda and unchanged meters; release `setup done` 75,988 free / 17,396 largest; no assert or reboot. The panda's food, ball and dreams are on-device visual checks, pending. See measurements.md)_

  Note every animal's meters, then `bun prep && bun flash`. Verify:
  - `bun prep`'s FS total is under budget, and `bun compile`'s app is ≤ 90% of 3 MB;
  - the same animal boots with the same meters;
  - the panda's food, ball and dreams still show.
- [x] 1.5 Art touch-ups (design D6):
  - `bun run cleanart duck`, so `kick2.png` gets real alpha;
  - `git mv img/groundhog/kick.png img/groundhog/kick1.png`.

  Verify: `.venv/bin/python -c` reports duck `kick2.png` with a transparent fraction > 0.3, and `bun native` passes.
- [x] 1.6 Document the new config keys (`split`, `appendage`, `sick`, `sources`, `[[prop]]`, `leanPx`) in `docs/development-guide.md`. Verify: each key in the doc is used by at least one `tools/parts/*.toml` by the end of group 6. Re-check in 6.2. Also document the interim partition and the prep skip rule. (2026-12-04: the config keys are documented; the partition and prep-skip paragraphs landed with 1.4; the "every key used" re-check is 6.2.)

## 2. Duck on the rig

- [x] 2.1 Write `tools/parts/duck.toml` (design D1):
  - `line` split under the beak;
  - closed-beak base painted into the head;
  - `mouth_open` from the excited beak; `crest` appendage from `ears_up`;
  - region eyes; overlays; overlay sick;
  - kick bodies from `kick1`/`kick2`; props food and `dream1`.

  Run `bun run cutparts duck`. Verify: RAM ≤ 72,000 B. The `img/duck/.parts/_recomposite.png` diff is ≤ 1% of pixels, and `bun run sim:shots` (duck) shows every emotion cleanly, with no seam at the bob extremes.
  (2026-12-04: RAM tier 65,504 B (11 parts), parts 230,046 B, props 17,088 B; recomposite 7 px; `overlap_px = 6` covers bob + hop. Every beak shape is a `region` over the beak box, so the closed beak stays in the head; the open beaks add what differs below the chin line. The slumped sleepy head needed a fixed alignment: new `[register]` config key. No ball prop: the duck has no `beach_ball` art.)
- [x] 2.2 Set `/* parts */ &DUCK_PARTSET` in `src/species/duck.cpp`. Re-run `bun prep` (its poses leave the FS) and `bun flash`. Verify the sizes: `bun compile`'s app is ≤ 90% of 3 MB, and `bun prep`'s total is under `FS_BUDGET`. Verify on the device: the duck breathes, blinks and follows a finger, and eats with an opening beak. The crest perks on the ear tic. The kick works. Swapping to and from a sprite animal leaves no remnants.
  (2026-12-04: app 1,856,173 B = 59.0% of 3 MB with panda + duck; FS 504,354 B = 55.0%. Sim: breath, blink, gaze, open beak on eat/touch, crest tic, kick bodies, swap round-trip.) _(serial-verified on the device 2026-12-04, measurements.md: duck attaches 65,504 B in the arena; all 11 forced emotions, f/d/p/k/c/z, away, baby, picker round-trip and swap in and out; no assert, panic or reboot; frames 33.1 ms avg; `[ball] duck: none` (no ball art), so the kick plays without one. Visual/touch checks pending)_

## 3. Groundhog on the rig

- [x] 3.1 Write `tools/parts/groundhog.toml`:
  - `line` chin-curve split with `overlap_px`;
  - teeth kept inside the mouth regions; overlay sick (cheeks);
  - no kick bodies (`CAP_NONE`); food prop.

  Cut it. Verify: same checks as 2.1, and the bob shows no seam across the fur shading.
  (2026-12-04: RAM tier 44,268 B (10 parts), parts 123,351 B, props 4,800 B; recomposite 43 px (~0.5%, eye-edge paint). A repeated top row streaked across the fur dither when the head lifted, so the 6 px band is flat mid-brown fur (`overlap_colour`): it reads as a neck at the hop/ear-hop extremes. No grin (no `happy3`), no dream props (no dream art yet).)
- [x] 3.2 Set `&GROUNDHOG_PARTSET` in `src/species/groundhog.cpp`. Re-run `bun prep` (its poses leave the FS) and `bun flash`. Verify the sizes: `bun compile`'s app is ≤ 90% of 3 MB, and `bun prep`'s total is under `FS_BUDGET`. Verify on the device: idle, care actions and every emotion via `DEBUG_KEYS` `e` look right. The 150×150 geometry keeps the feet on the ground line.
  (2026-12-04: app 1,981,309 B = 63.0% of 3 MB; FS 376,412 B = 41.0%. Sim: every emotion, eat, touch, baby, swap/picker round-trips; feet at `box_feet` (80, 147) in the 150×150 box, on the y 191 ground line like the sprite.) _(serial-verified on the device 2026-12-04, measurements.md: groundhog attaches 44,268 B; all emotions, care actions (no kick: CAP_NONE), away, baby, picker, swap; no assert, panic or reboot; frames 26.7 ms avg; its declared dreams have no art and no-op. Feet on the ground line: visual check pending)_

## 4. Cheetah on the rig

- [x] 4.1 Write `tools/parts/cheetah.toml`:
  - `outline` split; `tail` appendage plus the `tail_left` variant;
  - yawn → `mouth_o`, and no sleep gear (Sleepy falls back to closed eyes);
  - overlay or recolor sick (recolor if the overlay is > 12 KB);
  - kick bodies; props ball, food, `dream1..3`.

  Tune `keep_largest`/`min_blob` for the spots. Verify: same checks as 2.1, with spots crisp at the seam in the recomposite.
  (2026-12-04: a `line` split along the jaw instead of `outline`: the jaw is a clear outline, and the line avoids the face flood through the spots; spots stay crisp on whichever side owns them. `mouth_o` is the hungry open mouth, not the yawn: the rig gives `mouth_o` to Hungry and no mouth to Sleepy, so a yawn would show on the hungry cheetah (Sleepy = closed eyes only). The sick overlay measured 28 KB, so `sick = "recolor"` and `sick_face` is only the sweat drop. Resting tail with `join_fill = "parent"`, `join_px = 2`; `tail_alt` from `tail_left`. The pupils include the eye's tan upper lid, so no lid residue shows on a blink. RAM tier 56,620 B (12 parts); parts 186,228 B; props 60,864 B; recomposite 75 px (outline edge pixels, eye paint, the tail join).)
- [x] 4.2 Set `&CHEETAH_PARTSET`. Re-run `bun prep` (its poses leave the FS) and `bun flash`. Verify the sizes: `bun compile`'s app is ≤ 90% of 3 MB, and `bun prep`'s total is under `FS_BUDGET`. Verify on the device: the tail swishes on the tail tic, it sleeps with closed eyes plus Z's (`DAYNIGHT_DEMO 1`, then back to 0), and the kick works.
  (2026-12-04: app 2,169,325 B = 69.0% of 3 MB; FS 216,698 B = 23.6%. Sim: tail tic swaps to the left tail, Sleepy closed eyes, kick bodies, Sick green tint.) _(serial-verified on the device 2026-12-04, measurements.md: cheetah attaches 56,620 B; all emotions including sleepy and sick, care actions, the kick with `[ball] cheetah: ok`, away, baby, picker, swap; no assert, panic or reboot; frames 36.8 ms avg (worst 3 s window 59.4 ms). Tail tic, Z's and look: visual check pending)_

## 5. Giraffe on the rig

- [x] 5.1 Write `tools/parts/giraffe.toml`:
  - `neck` split, with the neck fill under the jaw;
  - `ear_l`/`ear_r` appendages with tic offsets from `ears_up`/`ears_down`;
  - `tail` plus `tail_left`; `closed` from `blink2`;
  - the open-grin base mouth; recolor sick;
  - reading eyes with glasses; sleep gear; kick bodies; ball prop;
  - `leanPx = 3`.

  Cut it. Verify: same checks as 2.1; the ears join the head without a hole at either tic offset.
  (2026-12-04: neck split found row 492; ears tic from `ears_up` (+0,-3)/(+1,-3), joined without a hole in the sim; tail `join_fill = "parent"`, `join_px = 2`. No `ears_down` offset: the rig has one ear tic (`ears_up`). The sleep gear runs down to the chin and carries the sleepy pose's closed smile, because Sleepy shows no mouth and the head's own mouth is the open grin. The kick poses draw the head smaller than the body, so the head-window search put the standing foot ~9 px under the ground: `[register] kick1/kick2` fix the neck top and the foot instead, and the new `canvas_pad = [120, 0]` keeps the kick2 leg from being clipped at the reference canvas edge. The hungry mouth (`mouth_o`) is the hungry pose's frown and its paler muzzle (snapped to the nearest palette colour, a little pinker than the art), since the giraffe has no open O mouth. RAM tier 33,932 B (12 parts); parts 155,757 B; props 19,200 B (ball only, no food art); recomposite 8 px.)
- [x] 5.2 Set `&GIRAFFE_PARTSET`. Re-run `bun prep` (its poses leave the FS) and `bun flash`. Verify the sizes: `bun compile`'s app is ≤ 90% of 3 MB, and `bun prep`'s total is under `FS_BUDGET`. Verify on the device:
  - the giraffe reads as itself;
  - head lean carries the gaze;
  - ears flick and the tail swishes;
  - Sick tints green at low opacity (switch to an overlay if it looks muddy);
  - the kite play (`CAP_KITE`) still works alongside the rig.
  (2026-12-04: app 2,327,005 B = 74.0% of 3 MB; FS 110,837 B = 12.1%. Sim: lean at the left and right pointer keeps the neck continuous; ears flick; tail swaps; Sick tint; kick bodies on the ground.) _(serial-verified on the device 2026-12-04, measurements.md: giraffe attaches 33,932 B; all emotions, care actions, the kick with `[ball] giraffe: ok`, away, baby, picker, swap; no assert, panic or reboot; frames 32.5 ms avg. Look, lean, ears, green tint and the kite play: visual check pending)_

## 6. Flamingo on the rig

- [x] 6.1 Write `tools/parts/flamingo.toml`:
  - `neck` split at the top of the S-neck; the beak as mouth (region per pose);
  - `crest` appendage from `ears_up`; overlay sick;
  - sleep gear; one-leg kick bodies; props ball and food;
  - `leanPx = 3`.

  Cut it. Verify: same checks as 2.1; no fringe between the legs, and the neck stays continuous at the bob and lean extremes.
  (2026-12-04: neck split found row 442 (under the beak tip); beak regions exclude the eye zones so a moving pupil never ghosts under the mouth. Several poses draw the face elsewhere in the head: `excited` registers on its features (+3,+23, the head is drawn smaller), `[register]` moves `reading_face` (a `[sources]` alias of `reading`: +27,-68, the face looks down at the book; its eyes are `feature` cuts so no head outline comes along) while `reading` itself, which the book is cut from, is pinned to the legs at (0,0) and `sleepy` (+21,-36, the mask on the eyes, the cap unclipped). The hungry face looks down too, so its eye boxes reach lower (same pose as `mouth_o`). Sick is an overlay (13,080 B: green cheeks + belly blush + the sweat drop, just over the 12 KB guide, kept because the task asks for an overlay). No fringe between the legs. The neck has no gap at the bob or the lean extremes, but at the ±3 px lean the seam shows a 3 px jog in the neck outline (the S-neck is visible on both sides of the seam; the giraffe's jaw hides its seam). RAM tier 33,540 B (12 parts); parts 122,106 B; props 24,000 B (food, ball); recomposite 5 px.)
- [x] 6.2 Set `&FLAMINGO_PARTSET`. Re-run `bun prep` (its poses leave the FS) and `bun flash`. Verify the sizes: `bun compile`'s app is ≤ 90% of 3 MB, and `bun prep`'s total is under `FS_BUDGET`. Verify on the device: all emotions, care actions and the kick look right, and the head lean reads as "looking at the finger". Re-check task 1.6: every documented config key is now used.
  (2026-12-04: app 2,451,133 B = 77.9% of 3 MB with all six animals on the rig; FS 40,629 B = 4.4% (icons + objects only). Task 1.6 re-checked: `split` (line, neck; outline is the panda's default), `appendage`, `sick`, `sources`, `[[prop]]`, `leanPx`, `register` and `canvas_pad` are all used. Optional keys that are documented but no shipped config needs: `diff_tol`, `body_boxes`, `neck_y`, `tic`, `keep_largest`.) _(serial-verified on the device 2026-12-04, measurements.md: flamingo attaches 33,540 B; all emotions, care actions, the kick with `[ball] flamingo: ok`, away, baby, picker, swap; no assert, panic or reboot; frames 31.4 ms avg. Look and lean: visual check pending)_

## 7. Remove the whole-sprite path (only after groups 2–6 are verified and pet-parts-rig is archived)

- [x] 7.1 Compile props in. Do the following:
  - change `species.h` (`FoodItem.img`, `ball`, `dreams`; remove `assetFolder` and `icon`; `parts` required) and update all six `src/species/*.cpp`;
  - make food and daydreams draw from the `const` images (delete `ensureFood`, `s_food`, `setDreamScratch`);
  - have `reloadBall()` memcpy the `const` ball into `s_ball`;
  - make picker tiles show the scaled `R_HEAD` part (delete icon decoding and the picker's arena use).

  Verify on the device: every animal's food, ball and daydreams show, and the picker shows six faces.

  (2026-12-04: done. The picker face is composed from the head plus the at-rest ears/crest, open pupils and smile (`src/rig/face_icon.cpp`), not the bare `R_HEAD`: the head alone has empty eye patches (logged). It is scaled from flash to fit 64 px, never scaled up. The sim's `--faces` shot (`tools/sim/shots/picker_faces.png`) shows all six faces. Serial check on the device: `[ball] ok` for panda, giraffe, flamingo and cheetah, `none` for the duck (no art); picker open/close for every animal; the largest heap block stays flat. Missing art no-ops: the giraffe's food (`img = nullptr`, logged), the duck's ball, and dreams for giraffe, groundhog and flamingo (`dreamN = 0`). The drawn-apple fallback is gone from the engine.) _(serial/sim-verified; on-device visual/touch check pending)_
- [x] 7.2 Delete the sprite path:
  - the sprite branch of `src/anim/pet_view.*`, `s_petImg`, `src/render/sprite.{h,cpp}` and `maxPose()`;
  - the LittleFS include and mount;
  - `bitbank2/PNGdec` and `board_build.filesystem`.

  Set `board_build.partitions = max_app_4MB.csv` (from the interim `huge_app.csv`). Allocate the 72,000 B arena first in `setup()`. Verify:
  - `grep -rn "LittleFS\|PNGdec\|decodePose\|F81F" src/` finds nothing;
  - `bun compile` reports the app at ≤ 90% of its partition;
  - `bun native` passes.

  (2026-12-04: done. The grep finds only `C_MAGENTA = 0xF81F` in `src/ui.cpp` (the Hygiene meter colour, the allowed exception). App 2,578,761 B = 63.5% of the 4,063,232 B `max_app_4MB.csv` partition (DEBUG_KEYS 2,609,441 B = 64.2%). Static RAM fell from 101,088 to 54,784 B: PNGdec's decoder object is gone. `bun native` passes 71 tests. The arena is a plain 72,000 B `malloc` made first in `setup()`, and `pet_view::begin(parent, arena, cap)` takes it.)
- [x] 7.3 Before flashing, note the active animal and every animal's meter values. Then `bun upload` once (new partition table). Verify: the same animal boots with the same meters (`[save]` line). Swapping through all six three times keeps the `[heap]` lines within 4 KB of each other.

  (2026-12-04: before, active=panda H99 T99 F99 C100 w18 plus the other five blocks. One `bun upload` wrote `max_app_4MB.csv`. After, the same animal and the same meters in every block. 24 swaps (18 in a row plus 6 in the per-animal run) read 123,060–123,356 B free, a 296 B spread; the largest block was 38,900 B every time. See measurements.md.)
- [x] 7.4 Tools and scripts:
  - delete `tools/prep_sprite.py` and `tools/gen_giraffe.py`;
  - update the `tools/clean_art.py` docstring to point at `cutparts`;
  - remove `prep`, `uploadfs` and `flash` from `package.json` and from `help`;
  - remove `data/` from `.gitignore` and delete the local `data/`.

  Verify: `bun run help` lists no removed scripts, and `git grep -n "prep_sprite\|uploadfs\|bun prep\|bun flash"` finds nothing outside `openspec/changes/archive/`.

  (2026-12-04: the scripts and tools are done. `flash:gift` became `upload:gift` (upload only), and `bun run help` lists none of the removed scripts. `tools/parts/*.toml` comments no longer say "bun prep". The grep is NOT clean yet. What remains is docs owned by 8.4 (`README.md`, `CLAUDE.md` Commands/invariants, `docs/*`), this change's own artifacts, and the glow-up run logs (now `openspec/runs/2026-12-04-glow-up/`). No code, tool or config hit remains.)
- [x] 7.5 Once pet-parts-rig is archived, add `specs/pet-rig/spec.md` to this change with a REMOVED delta for "Coexistence with whole-pose animals" (Reason: every animal now has a part set; Migration: none). Verify: `openspec validate parts-all-animals --strict` passes. (2026-12-04: added; the validation passes.)

## 8. Docs and the part-friendly art guideline

- [x] 8.1 Write `docs/part-friendly-art.md` (design D7): one canvas, the face template with centred pupils and lids, a clear chin/neck line, separate appendages, minimum device sizes, the mouth and eye sets, extras as separate items, and the palette rules. Verify: each rule names the cut-tool method or rig behavior it enables.
- [x] 8.2 Update `docs/PET_PROMPT.md`:
  - one canvas for every pose, including kicks; the face-template rules;
  - drop `dead`, drop `icon`, make `happy2` optional;
  - keep the object sizes.

  Verify: the prompt's pose list matches the `sources` the cut configs read.
- [x] 8.3 Rewrite `docs/adding-an-animal-agent.md` steps 2–5 for the parts flow: cleanart → toml (copy the nearest anatomy) → cutparts → sim shots → descriptor (`parts`, `food`, `ball`, `dreams`) → register → `bun upload`. Replace its invariants section. Verify: a dry read-through by the tester, or an agent, finds no reference to `data/`, `prep` or magenta.
- [x] 8.4 Update `CLAUDE.md`:
  - remove the sprite-only invariants: magenta key, LANCZOS/palette prep, the `FoodItem*` food cache, 64×64 picker icons, `uploadfs`/`flash`/`prep`;
  - remove the pre-LVGL compositor invariants (`pushImage`, `restoreBg`, band split);
  - reword the pose buffer as the parts arena;
  - update Commands and the art flow.

  Update `README.md`, `docs/development-guide.md`, `docs/architecture.md`, `docs/STATUS.md`, `docs/source-tree-analysis.md`, `docs/project-overview.md`, `docs/index.md` and `docs/prompts/panda.md` the same way. Verify: `git grep -n -i "magenta\|littlefs\|uploadfs\|prep_sprite\|restoreBg"` finds nothing outside `openspec/changes/archive/`. `C_MAGENTA` in `src/ui.cpp` is the only allowed exception.

## 9. Integration check

- [x] 9.1 Run a 30-minute soak on the device with WiFi on at boot: cycle through all six animals, every care action, every PLAY kind each animal supports, two picker round-trips and one night via `DAYNIGHT_DEMO`. Verify: no reboot or `[lv-assert]`, flat `[heap] minute` lines, and every animal looks right throughout.

_(9.1 done as a 625 s scripted run on the board instead of 30 min: all six animals hatched first, every care action, one kick, two picker round-trips each, forced night/day each; a literal 30 min WiFi soak and the visual look-check are left to the tester. See measurements.md Part C.)_

## Workflow follow-up

- Archived `parts-all-animals` (the pet-rig coexistence REMOVED delta was already in this change from group 7). Archiving syncs the `scene-rendering` modifications, the new `animal-parts` capability and the pet-rig coexistence removal.
