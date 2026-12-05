# Design

## Context

See proposal.md for motivation and scope. This is how the code stands on `main` (2026-12-04).

**Tricks** (play-and-games D9)
- `src/play/tricks.cpp` holds two keyframe tables, `FLIP` and `DANCE`. Each key is a held pose: whole-pet `dx/dy`, head `hdx/hdy`, `look`, and `uint8_t` flags `EARS|TAIL|GRIN|SHUT|UPSIDE|SPARK`. Bits 64 and 128 are free.
- `pet_view::trick` maps a pose onto `PetRig::Motion`, whose fields are ears, tail, grin, shut and upsideDown.
- The code assumes exactly two tricks in several places:
  - the ternaries in `trickDurationMs` and `trickPose`
  - `known[2]` in `pickTrick`
  - `announceTricks` (`main.cpp:1304`)
  - the `[play] trick %s` log line
  - the `t` debug key's `nextTrick ^= 1`
  - the native test's `wholePetBudget[]`
- The test budget is ≥ 5 poses per trick, head offsets within ±6 px, the whole pet within its budget, and the trick lands where it started.
- **Redraw cost:** a whole-pet step redraws the pet's box (about 55–65 ms under the snow decor). A head step redraws about half that. Face-part swaps redraw only the face region.

**Learning**
- `play::tricksForPoints` returns `TRICK_FLIP = 1` at 3 points and `TRICK_DANCE = 2` at 7.
- `addPlayPoint()` stores newly learned bits in `s_freshTricks`. `announceTricks()` shows the banner and performs the trick once.

**Play save**
- `src/io/play_save.cpp` uses NVS key `"play"`. It holds `PlaySaveV1` (28 B): magic `0x50`, version 1, and `Rec{points, tricks, bestCatch}` × 8 slots.
- Today, a record of any other size or version loads as fresh.

**BOOK**
- `onButton` calls `pet.read()`. That sets `sinceRead_ = 0`, so the pet shows the `Reading` emotion for 5 s, the top emotion. Each tap restarts it.
- The tap also calls `wakeFromStageNap` and `careNote(Read)`.
- `careNote` → `life::noteCare` only counts for Baby..Teen, with a cap of 4 per hour. It is the style counter, and this change leaves it alone.

**Daydream** (`main.cpp:2085`)
- It runs only when `e == Emotion::Happy`, which means every need is ≥ 30 (`LOW_THRESHOLD`), the pet is well and not grumpy, and nothing else is running.
- It shows for 3.8 s with a 20 s gap, cycling through `Species::dreams` (64×64 flash images).
- `anim::showDaydream(show, icon)` sets the image inside a 110×92 cloud drawn by a custom callback. The cloud holds a 64 px object.

**Need ask** (`main.cpp:2190`)
- When a need is below 30, `fx::say(icon_need_*_16)` shows a small speech bubble, at most every 20 s.
- `fx::speaking()` hides the daydream (visual-feedback "Bubble and daydream do not overlap").

**Rig parts**
- All six part sets have `closed_l/r`, `eyes_star_l/r`, `mouth_o`, `mouth_tongue`, `book` and `tail`.
- The ears differ: the giraffe has `ear_l/r`, the duck and the flamingo have a `crest`, and the others have neither.

## Goals / Non-Goals

**Goals**
- More tricks without new art, new transforms or a worse frame time.
- Books as a visible, paced second way to learn.
- One bubble that means "I want X", shown by the item, not a 16 px glyph.
- Old saves keep every learned trick.

**Non-Goals**
- Book progress UI (a "smartness" meter or a counter on screen). The spark and the banners are the feedback.
- Changing the reading pose, the sleepyhead style point or any care math.
- New per-species art. Food is reused, and the only daydream change is removing two pictures (D9b).
- A wave trick. No part set has arms or paws as separate parts.

## Decisions

### D1. Seven trick bits in the existing byte
- `TRICK_FLIP=1`, `TRICK_DANCE=2` (unchanged).
- `TRICK_WINK=4`, `TRICK_BOW=8`, `TRICK_PEEKABOO=16`, `TRICK_WIGGLE=32`, `TRICK_JUMP=64`.
- `enum class Trick` gets the same order: Flip, Dance, Wink, Bow, Peekaboo, Wiggle, Jump.
- The bit for a trick is `1 << (int)t`. The tables become one `static const` table of `{keys, count, durationMs}` indexed by `Trick`.
- `pickTrick` gathers the set bits into a `Trick known[7]`.
- **Why not a second mask for book tricks:** one bitmask keeps `pickTrick`, the save and the debug key simple. Points and books only decide which bits get set.

### D2. Learning from books in pure core
`src/core/play.{h,cpp}` gains three functions, all native-tested:
- `tricksForBooks(int books)`: the thresholds 2, 4, 7, 10 and 14 teach wink, bow, peekaboo, wiggle and jump.
- `newBookTricks(old, now)`: mirrors `newTricks`.
- `bookCounts(bool startedOk, bool stillOk, uint32_t sinceLastMs, bool haveLast)`: true when the read started eligible and is still fine at its end, and either the animal has no earlier counted book this boot or `sinceLastMs >= BOOK_GAP_MS`.

The tuning goes in `src/play/tuning.h`: `BOOK_GAP_MS = 20 min` and `BOOK_TRICK_AT[5] = {2, 4, 7, 10, 14}`.

The gap timestamp is per animal slot and RAM only: `s_lastBookMs[MAX_SP]` plus a "have" bit. After a reboot the first book counts, as the spec says. That is at most one extra book per power cycle, which is fine, and it avoids storing wall-clock time.

**Why a gap and not the hourly cap:** `noteCare`'s cap is tied to Baby..Teen and to the style counters. A single 20 min gap is easy to explain ("one book counts every 20 minutes"). It spreads the 14 books over several days of normal play, because of school and bedtime, which matches the "about a week to grow up" pace.

**What "eligible" means:**
- `life::Kind::Hatched`
- `pet.presence() == Home`
- not `petAsleep()`
- the pet is visible

Both the `reading` check and the `asleep` check run in `onButton` before `pet.read()` and `wakeFromStageNap`.

### D3. Count and celebrate at the end of the read
**At the tap**, `onButton(BTN_BOOK)` only records a pending read, `s_read = {slot, startedOk}`, when no read is pending yet. A tap during a read changes nothing, so a read counts at most once.

**At the end**, in `loop()`, when `pet.emotion()` leaves `Reading` with a read pending:
1. `stillOk` means the same `activeSpeciesIndex()`, `presence == Home`, the picker closed and the pet visible.
2. If `bookCounts(...)`:
   - Increment `books` (saturating at 255).
   - OR in `newBookTricks`, then call `writeNow()`.
   - Stamp the slot's gap.
   - `fx::burst(Spark)` at the head anchor.
   - If there are fresh bits, `announceTricks` with the highest new bit.
3. Clear `s_read`.

**Clearing early:** a species swap and opening the picker both clear `s_read`. Holding BOOK opens the picker, so the press that started the read never counts (play-activities "Holding BOOK for the picker").

`announceTricks` becomes generic: it looks up the banner `TextId` and the trick for that bit. As today it performs the trick only if `performTrick` allows it. Sick, asleep, eating, hidden and in-game refusals stay, and the trick stays learned either way.

**Why count at the end and not at the tap:**
- The pet is holding the book (`R_BOOK` shows while reading), and a trick on top of the reading pose would fight the expression.
- Counting, saving and celebrating happen in one place, with the right animal on screen. A learned trick can never end up with no banner.

### D4. Four new trick face cues
- `TrickPose::flags` and `Key::flags` widen to `uint16_t`, with four new flags:
  - `POSE_WINK = 64`: left eye closed only. Shows `R_CLOSED_L` and hides the left pupil.
  - `POSE_STAR = 128`: `R_EYES_STAR_L/R`.
  - `POSE_O = 256`: `R_MOUTH_O`.
  - `POSE_TONGUE = 512`: `R_MOUTH_TONGUE`.
- `PetRig::Motion` gets matching bools: `wink`, `star`, `mouthO`, `tongue`.
- Precedence while a motion is on:
  - eyes: `shut` > `wink` > `star` > expression eyes
  - mouth: `tongue` > `mouthO` > `grin` > expression mouth
- A missing part means the cue is skipped. The rig already treats absent roles as nothing drawn.
- These are slot visibility swaps on images that already exist: no allocation, no transform.

**Why not a "trick expression":** reusing the `Expression` table would reset blink and gaze state. Motion cues are already the pattern for grin and shut.

### D5. The five keyframe tables (budgets)
Times are in ms, and every key is held. In the native test's `wholePetBudget[]`:
- flip stays at 2, dance stays at 2
- wink 0, bow 0, peekaboo 0, wiggle 0, jump 2

| Trick | Keys (summary) | Whole-pet steps | Duration |
|---|---|---|---|
| Wink | look right + head tilt + grin → +wink → hold → grin → rest | 0 | 1000 |
| Bow | head +6 with eyes shut → hold → head −3 with grin and ears → head 0 with grin → rest | 0 | 1400 |
| Peekaboo | head +6, eyes shut (hide) → hold 600 → head −4 with star, O, ears and spark → head 0 with grin → rest | 0 | 1500 |
| Wiggle | head ±5 every 150 ms with tongue, alternating look, tail and ears flicks | 0 | 1200 |
| Big jump | crouch (head +5) → dy −16 with star and ears → land dy 0, head +5, spark → grin → rest | 2 | 1200 |

The summaries above are shorthand. Every table has at least 5 distinct keys before its end key, as the existing test requires (`poses >= 5`). For example, the wink is look+grin → tilt → wink → tilt+grin → grin → end, and the jump is crouch → up → land+spark → spring back → grin → end. Head offsets stay within ±6, and every table ends at dy 0.

**Jump height:** the jump's `dy` (−16, against the dance's −8) must clear the top bar on the giraffe, the tallest animal. The sim look-check confirms it. If it touches the bar, drop to −14. (Outcome: with the head stretched up, even −14 touched the bar on 5 of 6 animals, so the jump keeps −16 for the body and tucks the head in at the apex, `hdy` +6: the head top rises about 10 px, like the dance's, and every animal stays clear. User decision, 2026-12-05.)

The wiggle is head-only on purpose. A whole-pet left-right wiggle would be 6–8 whole-pet steps, about 400 ms of redraw.

### D6. Play save v2 with a forward migration
`Rec` becomes `{points, tricks, bestCatch, books}` (4 B), giving `PlaySaveV2` = 4 + 8×4 = 36 B (`static_assert`). Loading works like this:
- **Size 36, magic `0x50`, version 2:** load as is.
- **Size 28, magic `0x50`, version 1:** copy the three fields per slot, set `books = 0`, mark dirty, and log `[play] v1 -> v2`.
- **Anything else:** fresh, as today.

The first write after a migration stores v2. Registry slots stay append-only.

### D7. Wishes in core: `Pet::wish()`
- `enum class Wish : uint8_t { None, Food, Drink, Play, Clean, Medicine }`, plus `Pet::WISH_THRESHOLD = 40`.
- `wish()` returns `Medicine` when sick. Otherwise it returns the lowest of Hunger, Thirst, Fun and Hygiene below 40, with ties in the `StatId` order that `emotion()` uses, or `None`.
- It is pure and native-tested in `test_pet`.

**Why 40, not `LOW_THRESHOLD` (30):** the wish is an early, gentle hint before the face turns sad. At 30 the face and the bubble would always arrive together.

### D8. One thought bubble: wish, else daydream
In `main.cpp` the daydream scheduler becomes a bubble scheduler, `s_bubble`, with `{active, start, next, what}`.

**The bubble is allowed when** the active animal is hatched (`!s_eggOn`, `life::Kind::Hatched`), the pet is home and visible, not asleep (`slp`, night sleep, nap), and none of these is running: eating, a play animation, cleaning, mode ≠ Normal (bath, bedtime, menu or game), the party, the picker, a trick, or `Reading`. `fx::speaking()` still hides it, as today.

**What it shows:**
1. If `pet.wish() != None`, show the wish: 3.8 s on, then the next bubble 12 s later.
2. Else, if the shown emotion is `Happy`, show the next daydream picture as today: 3.8 s on, 20 s gap.
3. Else nothing.

If the wish changes or ends while the bubble shows (after FEED, for example), the bubble hides at once and the schedule continues.

**`anim::showDaydream` becomes `anim::showThought(bool show, const void* img)`:**
- It takes any image, centred in the cloud. `main` resolves the picture.
- Food is `activeSpecies().food->img`. If it is null, there is no bubble for that wish.
- The other wishes use the wish icons (D9).
- Daydreams use `Species::dreams[i]`.
- The gaze glance (pet-rig "Gaze during play and daydreams") is unchanged.

The `s_nextAsk` / `fx::say(NEED16[...])` block is deleted.

### D9. Wish pictures are 40 px flash icons
`tools/ui_icons.py` gains rows that derive 40×40 icons from the existing 4× sources, the same way the 10 and 16 px need icons are made:
- `wish_ball` from `ball` (80 px source → 40)
- `wish_soap` from `soap`
- `wish_medicine` from `medicine`

`tools/draw_ui_icons.py` gains one source, `glass`: a candy-style tumbler with water, matching the look of `src/ui/drink.cpp`. It becomes `wish_glass` (40).

Every wish picture is 40 px, the same size as the species' food (40×40), so all the pictures read the same size in the cloud. They are const flash images: no scaling, no RAM, about 4.8 KB of flash each (about 19 KB total).

**Why not reuse `drawDrink` or scale 20 px icons:**
- `drawDrink` is a fixed 20×26.
- LVGL image scaling is a software transform on every redraw, and the cloud moves with breathing.
- The kick ball is 80×80 and has a RAM copy.

### D9b. Drop the daydreams that look like wishes (user decision)
Only four animals have daydreams:
- panda: heart, bao, butterfly
- cheetah: yarn ball, sun, medal
- duck: lotus
- giraffe, groundhog and flamingo: none

Two of these collide with the wish set: the panda's `dream2` (the bao, food) and the cheetah's `dream1` (the yarn ball, a ball).

Remove those `[[prop]]` roles from `tools/parts/{panda,cheetah}.toml` and re-cut. The generated `<SP>_PROP_DREAM_N` / `_DREAMS` shrink to 2, and the descriptors already read them, so no species code changes. Renumber the remaining roles (`dream1`, `dream2`) only if the cut tool requires consecutive numbers.

The cheetah's daydreams (yarn, sun, medal) and the duck's lily are drawn in code by `tools/pixel_props.py` (commit `f904f1a`, which replaced the X-eyed animals). So the yarn also leaves that script's table (`("cheetah", "dream1", yarn)`), and its PNG is deleted, so a re-run of the script doesn't bring it back. The panda's bao is hand-made art: its PNG stays in `img/panda/objects/`, and only the toml role goes.

The "no wish look-alikes" rule goes into the animal playbook (`docs/adding-an-animal-agent.md`) and `docs/PET_PROMPT.md`.

**Alternatives the user rejected:** no daydreams at all, or a differently styled wish cloud.

### D10. Text
New `TextId` values `TrickWink`, `TrickBow`, `TrickPeekaboo`, `TrickWiggle` and `TrickJump` (each `%s` = name), in NL and EN:
- knipogen / learned to wink
- buigen / learned to bow
- kiekeboe spelen / learned to play peekaboo
- wiebelen / learned to wiggle
- hoog springen / learned the big jump

There are no diacritics, so `font_range.h` is unchanged. The `test_text` table check covers the new rows.

### D11. Debug keys and serial
- `t`: grants all seven bits and performs the next trick in order, cycling through all seven.
- `R`: one counted book, ignoring the gap. The end-of-read moment runs as normal.
- `[play] trick <name>` uses a name table.
- `[play] <sp> book n=<books> tricks=<mask>` is logged per counted book.
- The begin log gains `books=`.

## Risks / Trade-offs

- **[A wish every 16 s feels naggy]** → Wishes start at 40, so the face is still happy for a while. A shorter gap is tunable (`WISH_GAP_MS`). Medicine and the HOME context button already nag in their own way. If it is too much on-device, raise the gap to 20 s.
- **[The child taps BOOK repeatedly and sees no progress]** → Every read still plays. Only counted books end with a spark, which teaches the rhythm without any "no" message (kind-care: never punish).
- **[The jump touches the HUD on the giraffe]** → The sim look-check (task) and the fallback height in D5.
- **[The wink looks wrong on a set whose `closed_l` is drawn for the other eye]** → The sim look-check of wink on all six animals. Swap to `closed_r` per set only if needed (descriptor-free: the rig picks the left role).
- **[Face cues during a trick clash with the expression]** → Cues only apply while `motion_on_`. `clearMotion()` restores the expression, as grin and shut do today.
- **[Flash budget]** → About 19 KB of icons on a 3.875 MB app partition. Check `bun compile`'s size line before and after.
- **[A v1 save with 28 B on another version byte]** → Only magic `0x50` with version 1 and 28 B migrates. Anything else is fresh, as today.

## Migration Plan

No user action is needed. The first boot on the new firmware migrates `"play"` v1 → v2 in RAM and writes v2 on the next play event, the next counted book or the throttled tick.

Rollback means flashing the old firmware. It reads a 36 B record as unknown and starts play fresh, so tricks would be lost. Avoid rolling back on the gift board after it has run this firmware, or `bun erase` first.
