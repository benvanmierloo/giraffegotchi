# Tasks

Each numbered group is one story: build it, `bun upload`, check it on the device, then commit. `bun native` must stay green after every group. Look-checks use `bun run sim` headless shots; LOOK at the PNGs.

## 1. Trick vocabulary: seven tricks, four new face cues (no new tricks yet)

- [x] 1.1 In `src/play/tricks.h`, widen `TrickPose::flags` to `uint16_t` and add `POSE_WINK / POSE_STAR / POSE_O / POSE_TONGUE` (design D4). Replace the two-trick ternaries in `trickDurationMs` / `trickPose` with one table indexed by `Trick` (`TRICK_COUNT` entries, still Flip and Dance), and make `pickTrick` gather all set bits up to `TRICK_COUNT` (design D1). The enum and the bits grow in 2.1, together with their tables. Verify: `bun native` passes the existing flip and dance tests unchanged.
- [x] 1.2 In `src/rig/pet_rig.{h,cpp}`, add `Motion::wink / star / mouthO / tongue`. Apply them as slot visibility while `motion_on_`, with the D4 precedence (eyes: shut > wink > star; mouth: tongue > O > grin). A missing part is skipped. Map the new flags in `pet_view::trick` (`src/anim/pet_view.cpp:227`). Verify: `bun compile` succeeds, and `bun run sim` builds.
- [x] 1.3 In `src/main.cpp`, make the trick plumbing generic: a name table for the `[play] trick <name>` log, `announceTricks` driven by a bit → `{Trick, TextId}` table (highest new bit wins), and the `t` debug key granting every known bit and cycling `nextTrick` through `TRICK_COUNT` (design D11). Verify: `bun compile` succeeds, and on the device `t` still flips, then dances.

## 2. Five new tricks

- [x] 2.1 Add `TRICK_WINK..TRICK_JUMP` (4..64) to `src/core/play.h` and extend `enum class Trick` in the same order (`TRICK_COUNT` = 7). Add the WINK, BOW, PEEKABOO, WIGGLE and JUMP keyframe tables to `src/play/tricks.cpp`, each with ≥ 5 keys before the end key, and their durations in `src/play/tuning.h`, per design D1 and D5. In `test/test_play`:
  - extend `wholePetBudget[]` to 7 entries {2, 2, 0, 0, 0, 0, 2}, so the existing budget test covers all seven
  - add asserts that wink uses `POSE_WINK`, peekaboo `POSE_STAR | POSE_O`, wiggle `POSE_TONGUE`, and that the jump's highest `dy` is above the dance's
  - add a `test_pick_trick` case: a mask with all 7 bits picks every trick across `r`

  Verify: `bun native` passes, and on the device `t` cycles all seven.
- [x] 2.2 Add the five `TextId` rows (`TrickWink..TrickJump`, `%s` = name) to `src/core/text.{h,cpp}` with the NL/EN strings from design D10. Verify: `bun native` (`test_text`) passes, and the strings match the play-activities spec scenarios ("Mochi kan nu kiekeboe spelen!", "Mochi learned the big jump!").
- [x] 2.3 Extend the sim's `--trick` to accept `wink|bow|peekaboo|wiggle|jump` (`tools/sim/main.cpp:274`, `app::playTrick`). Shoot each new trick at 2–3 key times for all six species into `tools/sim/shots/` (add the shots to `tools/sim/shots.sh`). Verify by looking at the PNGs:
  - the wink shuts one eye on every animal
  - the big jump on the giraffe stays clear of the top bar (else lower `dy` to −14, D5)
  - star eyes and the O mouth show in peekaboo
  - the tongue shows in the wiggle
- [x] 2.4 Device check: use `t` to step through all seven tricks on the panda and the giraffe while watching `[rig]` frame-time lines. Verify: no trick frame is slower than the flip's, and each trick returns to the rest pose.

## 3. Books teach tricks

- [x] 3.1 Add `tricksForBooks`, `newBookTricks` and `bookCounts` to `src/core/play.{h,cpp}`, and `BOOK_GAP_MS` and `BOOK_TRICK_AT` to `src/play/tuning.h` (design D2). Add native tests:
  - 2 books → wink; 14 → all five; 13 → 14 is newly jump
  - a book within 20 min doesn't count; the first book after boot counts
  - not eligible at the start, or not fine at the end → doesn't count

  Verify: `bun native` passes.
- [x] 3.2 Move the play save to v2 (`src/io/play_save.{h,cpp}`): `Rec.books`, a 36 B `static_assert`, the v1 (28 B) → v2 migration and `books=` in the begin log (design D6). Verify on the device: flash this over a board that has v1 play data (flip learned). The log shows `[play] v1 -> v2`, then the same `pts= tricks= best=` with `books=0`, and the same values after a reboot.
- [x] 3.3 Book counting (design D3): the pending read at the BOOK tap (checked before `pet.read()` and `wakeFromStageNap`); the count, the per-slot gap stamp, `writeNow` on a new trick, a spark at the head and `announceTricks` when the read ends; `s_read` cleared on a swap and when the picker opens. Add debug key `R` (starts a read that counts, gap ignored) and the `[play] <sp> book n= tricks=` log. Verify on the device:
  - two `R` reads → after the second, sparks, the "kan nu knipogen!" banner and a wink
  - a real BOOK tap right after doesn't count (no spark, n unchanged)
  - holding BOOK into the picker doesn't count
  - a sick pet that learns via `R` shows the banner but doesn't perform the trick
- [x] 3.4 Update the docs: the CLAUDE.md "Play" bullet and the debug-key list (`t` = all seven, `R` = book); `docs/architecture.md`'s tricks/play-save notes (v2, books). Verify: `grep -n "flip\|dance\|play_save\|\"play\"" CLAUDE.md docs/architecture.md` shows no stale two-trick or v1-only description.

## 4. Wish bubbles

- [x] 4.1 Add `Wish`, `WISH_THRESHOLD = 40` and `Pet::wish()` to `src/pet.{h,cpp}` (design D7). Add tests in `test/test_pet`:
  - all needs ≥ 40 → None
  - Thirst 35 → Drink
  - Hunger 20 and Fun 20 → Food (tie order)
  - sick with Hygiene 10 → Medicine

  Verify: `bun native` passes.
- [x] 4.2 Add the `glass` source to `tools/draw_ui_icons.py` (a candy tumbler matching `src/ui/drink.cpp`). Add the `wish_glass`, `wish_ball`, `wish_soap` and `wish_medicine` 40×40 rows to `tools/ui_icons.py`, then run `bun run icons:draw` and `bun run icons` (design D9). Verify: `src/ui/icons.h` declares the four `icon_wish_*` (40x40), the `--sheet` look-check shows them crisp, and the `bun compile` size line grows by about 20 KB, not more.
- [x] 4.3 Replace `anim::showDaydream(show, icon)` with `anim::showThought(show, img)`, keeping the gaze glance (`src/anim/engine.{h,cpp}`). In `main.cpp`, replace the daydream scheduler and delete the `s_nextAsk` / `fx::say(NEED16[...])` ask (design D8): wish first (3.8 s on, 12 s gap), else happy daydreams (3.8 s on, 20 s gap). Apply the full set of pause conditions, including Reading, a trick, the party and mode ≠ Normal, and hide at once when the wish changes. Verify: `bun compile` succeeds, and `grep -n "NEED16\|s_nextAsk" src/main.cpp` finds nothing.
- [x] 4.4a Drop the look-alike daydreams (design D9b): remove the bao role from `tools/parts/panda.toml` and the yarn-ball role from `tools/parts/cheetah.toml`. Also take the yarn out of `tools/pixel_props.py`'s table and delete its PNG, renumbering the cheetah's sun and medal if the roles are renumbered. Then run `bun run cutparts panda` and `bun run cutparts cheetah`. Add the "a daydream never looks like food, a drink, a ball, soap or medicine" rule to `docs/adding-an-animal-agent.md` and `docs/PET_PROMPT.md`. Verify: `PANDA_PROP_DREAM_N` and `CHEETAH_PROP_DREAM_N` are 2, and `bun run sim -- --species panda --play dream` shots show only the heart and the butterfly.
- [x] 4.4 Add a sim `--wish food|drink|play|clean|meds` option (next to `--play dream`) and shots for the panda and the giraffe. Verify by looking at the PNGs: the panda's food wish shows its own food, each picture sits centred in the cloud, and none is clipped.
- [x] 4.5 Device check with the `DEBUG_KEYS` fast-forward (`F` +1 h) until a need is below 40. Verify:
  - a wish bubble with the matching item appears within about 16 s, and no small speech-bubble ask appears
  - FEED during a food wish hides it at once
  - `m`, or the sick path, shows the medicine wish
  - with all needs high, the old daydreams return
- [x] 4.6 Update docs: the CLAUDE.md gotchas line about daydream objects and props (wish pictures are 40 px UI icons plus the species food), and the `docs/architecture.md` foreground notes. Verify: `grep -n -i "daydream" CLAUDE.md docs/architecture.md` reads correctly.

## 5. Integration

- [x] 5.1 Run the full `bun native` and update the test count in `CLAUDE.md` (Testing and State sections) and in `package.json`'s help line. Verify: the numbers match the Unity summary.
- [x] 5.2 Do a play-through on the device with a fresh `play` record (`E` resets life only; use a board without play data, or a v1 board), covering the spec scenarios end to end: cuddles still teach flip, books teach wink, taps pick among all learned tricks, and a wish turns into a daydream after care. Verify: `openspec validate books-tricks-wishes --strict` passes, and every scenario in the two delta specs was seen on the device or in the sim.

## Workflow follow-up

- 2.4, 3.3, 4.5 and 5.2 were ticked on the user's call (2026-12-05) without the full on-device pass. Covered: the panda trick frame times and the `R` reads, migration and `[bubble]` lines over serial. Not seen yet: the giraffe's tricks on the board, real BOOK taps (gap, picker hold, swap, sick), FEED by touch during a wish, the sick medicine wish, and the panel look. The user reports back if something is wrong.

- Archive the change (`openspec-archive-change`) after the on-device checks, which syncs the play-activities and visual-feedback deltas into the main specs.
