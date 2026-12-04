# Proposal

## Why

The 9-year-old voted for touching the pet, not only pressing buttons. Her picks were rub to cuddle, a sponge bath, a bedtime blanket with lights out, a catch-the-food game, memory match with the six animal icons, and a pet that learns tricks.

Today PLAY rotates through four short canned animations, and CLEAN is an instant sparkle. Nothing responds to a finger on the pet.

The LVGL renderer gives us touch events on any object. The parts rig (`pet-parts-rig`) can move the pet's parts freely. `candy-redesign` supplies particles, picture bubbles and a banner. With those in place, these interactions are mostly orchestration plus a little drawing.

## What Changes

- **Rub to cuddle.** Rubbing a finger back and forth over the pet earns hearts.
  - Each beat of rubbing adds a little Fun and shows a heart where the finger is.
  - The amount is measured by how far the finger travels over the pet. A jitter floor and a per-sample cap filter out the resistive panel's noise.
  - A short tap on the pet makes it hop, or do a trick it has learned.
- **Sponge bath.** CLEAN starts a bath instead of an instant sparkle.
  - A sponge follows the finger, and scrubbing over the pet fills a progress bar while soap bubbles rise.
  - A full scrub gives today's clean: Hygiene goes up and all poop goes. The pet then says "squeaky clean".
  - Leaving early costs nothing.
- **Bedtime blanket and lights out.** This is the interaction for `kind-care-rules`' tuck-in.
  - In the night window, the tuck-in control opens bedtime: a blanket and a lamp appear.
  - She drags or taps the blanket onto the pet, then taps the lamp. Lights out completes the tuck-in.
- **Play menu.** PLAY opens a menu with big tiles: Catch, Memory and Quick play. Quick play is today's butterfly, bubbles, kite and kick. Games don't start while the pet is an egg, at school or at grandma's. A tucked-in pet answers with a sleepy bubble.
- **Dutch and English.** Every message goes through `kind-care-rules`' `tr()` table, with Dutch as the default.
- **Catch the food.** A full-screen 15 s round.
  - The active animal's own food falls from the sky, with the occasional star. The bamboo is the panda's food; each animal has its own.
  - The pet follows her finger left and right. A cheerful banner shows the count at the end, plus "new best!" when the animal beats its own best.
- **Memory match.** A full-screen 4×3 grid: six animal icons, two of each. There is no timer and no way to fail, and a complete board ends with "all pairs found!".
- **Games stop the clock.** While a game is open, needs do not decay and no poop appears. Every game has a clear exit and an idle timeout.
- **Games are just for fun.** A game with anything caught or found counts as one play under `kind-care-rules` (Fun up, weight burn) and gives the animal a play point. There are no coins, prices, shop or rewards to collect. Snacks stay a plain care action from `kind-care-rules`.
- **Tricks.** Each animal earns play points from finished games and cuddle sessions.
  - At set thresholds it learns **flip** and then **dance**. The banner announces each one.
  - Tricks are motion only, played through the rig, so only rigged animals perform them. The others hop.
  - Progress still counts for unrigged animals, so their tricks appear once they get a rig.
- **Save.** Its own versioned NVS slot, `play`, holds each animal's play points, learned tricks and best catch count. This is the agreed layout: one slot per feature (`pet`, `life`, `play`, `grove`, settings), and the care slot is untouched.
- **No new care math.** Baths, games and bedtime call the `kind-care-rules` actions (`clean`, `play`, `tuckIn`), and their numbers live there. The only new number is a cuddle beat's +3 Fun.

## Capabilities

### New Capabilities
- `play-activities`: touch interactions with the pet in its world. It covers rub to cuddle, the tap reaction, the sponge bath, the bedtime blanket and lights out, and learning and performing tricks.
- `mini-games`: the play menu and the full-screen games. It covers catch, memory match, when games can start, the paused care clock, game entry and exit, the result banner and the per-animal best catch.

### Modified Capabilities
- `touch-controls`: `Action buttons`. PLAY opens the play menu instead of rotating play kinds, and CLEAN starts the sponge bath.
  - The block is copied from `candy-redesign`'s MODIFIED version, which is expected to be archived first.
  - `grove-and-rooms` edits the same requirement later. Each change must re-copy it from `openspec/specs/` before archiving.

## Impact

- **Dependencies:**
  - **`candy-redesign` (change 4)**, and through it **`pet-parts-rig` (change 1)**. This change uses:
    - the particle pool (8 particles at most);
    - picture speech bubbles;
    - the celebration banner;
    - the list-driven action bar and its icon set;
    - the theme.
  - **`kind-care-rules` (change 3)**, which the brief's dependency list omits. This change uses:
    - the tuck-in action and the night window, for bedtime;
    - "play burns weight", for games;
    - the away and school states that disable care.
  - **Assumed rig hooks from `pet-parts-rig`:**
    - a feet placement that can move every frame;
    - a whole-pet motion overlay (offset, rotation and squash about a pivot), applied per part;
    - a head anchor;
    - a transient mouth-open.

    If the rig does not export them, this change adds them to the rig module.
  - **`kind-care-rules`' `ui-text`:** every new message goes through `tr()` with Dutch (the default) and English, for example "15 gevangen! Goed gedaan!" and "Mochi kan nu een salto!".
  - **`hatch-and-grow` (change 5):** if present, the life-stage scale sets the catch hit-box, and a bath or a game feeds its style counters through the existing care actions. No egg interactions.
- **Code:**
  - New `src/play/` modules:
    - `cuddle`;
    - `bath`;
    - `bedtime`;
    - `tricks`;
    - `menu`;
    - `catch_game`;
    - `memory_game`.
  - `src/main.cpp`:
    - the PLAY and CLEAN actions;
    - routing a pet hit object;
    - game mode, which freezes the care clock by advancing `lastTick` without feeding `pet.update`.
  - `src/anim/engine.*`: hosts the sponge, blanket, lamp and falling-item objects in the foreground pool.
  - `src/ui.*`: procedural art for the sponge, blanket, lamp and star.
  - New `src/io/play_save.{h,cpp}`.
  - A small pure `src/core/play.{h,cpp}` for rub and scrub accumulation, trick thresholds and catch scoring, with a few `bun native` tests.
- **Memory:**
  - No runtime allocation larger than about 4 KB.
  - Memory-match icons come from the species picker's icon source:
    - today, they are decoded into the hidden pose buffer;
    - after `parts-all-animals`, they are its flash images.
  - Falling food reuses the eat animation's food image.
  - `include/lv_conf.h` is unchanged.

## Non-goals

- **Rooms.** Where bath, bed and games live, and the room-based button bar, belong to `grove-and-rooms`. This change works on today's single scene.
- **Care rules.** Decay, sickness, grandma, the meal and snack numbers, weight rules, the bedtime window and grumpiness belong to `kind-care-rules`.
- **Look and effects.** The particle, bubble and banner systems, the theme and the button styling belong to `candy-redesign`.
- **Wave trick.** It needs separate arm parts. It is out of scope unless `parts-all-animals` ships arm parts, and then it is a small follow-up.
- **Coins, currency, shops, prices and buying anything** (the user ruled this out), and a wardrobe.
- **Life stages, eggs, names and style.** These belong to `hatch-and-grow`.
- **Not planned at all:**
  - sound;
  - high scores or leaderboards;
  - multiplayer;
  - timed pressure in memory;
