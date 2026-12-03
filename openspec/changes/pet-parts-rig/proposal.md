# Proposal

## Why

Today each pose is a whole 150×160 picture: PNG files on LittleFS, decoded into the pose buffer, so the pet can only jump between drawn frames. The parts spike showed on the real board that a panda built from separate parts runs fast. It breathes, blinks, follows the finger with its eyes, and becomes a baby by rescaling, with no extra drawings. The glow-up builds on that. Speech bubbles, hatching, growing up and tricks all need a pet that LVGL can move and scale. So the rig comes first, for the default animal (the panda, "mochi").

## What Changes

- **Cut tool in the repo.** Port the spike's `cut_parts.py` to `tools/cut_parts.py`.
  - Each species gets a cut config in `tools/parts/<species>.toml`, so the tool is not panda-only code.
  - It registers each source pose to `happy.png`, including poses on another canvas (`kick1`, `kick2`).
  - It writes `src/art/<species>_parts.{c,h}`: generated `const` LVGL RGB565A8 images plus the part layout.
  - It fails loudly when a species' RAM-tier parts exceed the parts arena.
  - New script: `bun run cutparts <species>`.
- **The rig module** goes in `src/rig/`. It is the spike's `PetRig`, generalized to any species' part set and kept free of Arduino code.
  - Idle life: breathing, blinking and look-around.
  - Eyes follow a touch anywhere on the screen. Touching the pet opens its mouth.
  - Proportions (head, body, eyes) can change with a smooth tween.
  - It reports live anchor points (head top with half-width, mouth, feet). The head anchor is exported as `petHeadAnchor(x, y, halfW)` for candy-redesign's speech bubbles and hatch-and-grow's accessories.
- **Expressions from part combinations.** All ten current emotions (happy, hungry, thirsty, bored, sad, sleepy, dirty, sick, excited, reading), plus `Grumpy` from kind-care-rules, are shown by combining parts. There is no dead look: kind-care-rules removes death. "Away" (school or grandma) means the pet is not drawn; it is not a pose.
  - The cut tool extracts the extra eyes, mouths and overlays from the existing panda poses. Examples: the sad eyes, the sick tint, the sleep mask and nightcap from `sleepy.png`, the book from `reading.png`, and the kick bodies.
- **Existing animations drive the rig.** Eat, drink, sleep, daydream, play, kick, clean and the idle tics drive the rig instead of decoding pose PNGs. The single pose-writer priority (kick > tic > emotion) is kept.
- **Coexistence.** `Species` gets an optional part-set pointer. When it is set, the rig draws that animal; otherwise the existing whole-sprite path does, unchanged. Only the panda gets a part set here; the other five species keep their sprites.
- **Active animal in RAM.**
  - The active animal's frequently drawn parts are copied into the existing 72 KB pose buffer, which is reused as the parts arena: no new heap.
  - Its rarely shown parts, and every other animal's parts, are drawn straight from flash.
  - A species swap or closing the picker re-copies the parts (about 25 ms).
- **Mac simulator.** Port the spike's SDL2 simulator to `tools/sim/` as a dev tool (`bun run sim`). It builds the real `src/rig/` and the generated parts, has a headless screenshot mode, and needs no flashing to check an expression.

## Capabilities

### New Capabilities
- `pet-rig`: how a pet that has a part set is drawn and animated from parts. It covers:
  - idle life, eye-follow and touch reaction;
  - the emotion expressions, and how the existing animations play on the rig;
  - proportions and live anchors;
  - memory tiers (RAM vs flash) and coexistence with whole-sprite animals;
  - the cut tool and the simulator.

### Modified Capabilities
- None. `scene-rendering` and `touch-controls` keep their current requirements. The panda's food, ball, daydream and icon images still come from the sprite filesystem in this change.

## Impact

- **Code:**
  - new `src/rig/` and generated `src/art/panda_parts.{c,h}`;
  - `src/species/species.h` (forward-declared part-set field) and `src/species/panda.cpp`;
  - `src/anim/engine.{h,cpp}`: pose writes go through a pet-view seam (`src/anim/pet_view.{h,cpp}`) instead of calling `sprite::decode*` directly;
  - `src/main.cpp`: kick, swap, picker close, hiding the pet while away, touch into the rig, and anchors for the foreground effects.
- **Tools:** new `tools/cut_parts.py` and `tools/parts/panda.toml`; `package.json` scripts (`cutparts`, `sim`); new `tools/sim/` (CMake, SDL2, LVGL pinned to 9.6.0).
- **Build:** pin `lvgl/lvgl@9.6.0` in `platformio.ini` so the simulator and the firmware render identically. Flash grows by roughly 190 KB of panda parts, which fits the 2 MB app slot (firmware is 1.31 MB today). Heap use is unchanged, because the parts arena is the existing pose buffer.
- **Tests:** one or two `bun native` cases for the pure emotion-to-expression mapping. Everything else is verified on the device or in the simulator.
- **Ordering with kind-care-rules:** none required. This change works whether kind-care-rules lands before or after it (design D14). Whichever lands second adds the one-line `Grumpy` row. A compile-time exhaustive switch makes that impossible to forget.
- **Text / language:** this change adds no user-visible text. The rig is pictures only, and debug serial logs stay English. So it has no dependency on kind-care-rules' `tr()` string table (`ui-text`, Dutch default + English).
- **Dependencies:** none upstream. `parts-all-animals` (change 2) depends on this change. So do `candy-redesign` (speech bubbles use the head anchor), `hatch-and-grow` (life stages use the proportions API and a head-anchored accessory) and `play-and-games` (tricks move the rig).

### Non-goals (owned elsewhere)
- Part layouts for giraffe, groundhog, flamingo, cheetah and duck, removing the whole-sprite path, LittleFS and PNGdec, and the part-friendly art guideline: all in **parts-all-animals**.
- Care-rule changes (grandma instead of death, `Grumpy`, sickness and medicine, school mode) and removing the prank death: **kind-care-rules**. This change only shows the states. "Away" (school or grandma) just needs the rig to be hideable. No dead parts are cut.
- Life stages, the egg and when baby/kid/teen proportions apply: **hatch-and-grow**. This change only provides the proportions API and a dev toggle.
- Speech bubbles, sparkles and the new theme: **candy-redesign**.
- Rub-to-cuddle, bath, tricks and games: **play-and-games**. The mouth opening while the pet is touched is a reaction only. It changes no stats.
- New art. Only parts cut from the existing panda poses are used.
