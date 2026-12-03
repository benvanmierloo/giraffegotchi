# Proposal

## Why

The render layer is a hand-built graphics engine. It includes a dirty-rect compositor, magenta-key blits, byte-swap rules, a `restoreBg` eraser, in-box/out-of-box split drawing, and hand-drawn meters, buttons and picker. Most of the hard-won invariants in CLAUDE.md exist only because we wrote this ourselves. The uncommitted `src/render/compositor` is a second iteration of the same engine.

LVGL is the standard retained-mode graphics library for MCUs, and it already provides dirty-region redraw, z-ordered layering, per-pixel alpha, image rotation, widgets and touch input. It runs on this exact board (ESP32-2432S028R) with the drivers we already use. Moving to LVGL now, before more animals and effects pile onto the custom engine, removes that code instead of growing it.

## What Changes

- Replace the custom compositor, the panel-direct drawing and the magenta-key blits with LVGL v9 as the single renderer. The pet, food, dream bubble, beach ball and scene become z-ordered LVGL objects, and LVGL decides what to redraw.
- Make sprite transparency real alpha in RAM. PNGs on LittleFS are still decoded on-device, but into an alpha-carrying buffer, and the magenta key becomes a prep-time and decode-time detail instead of a render rule.
- Rebuild the meters, action buttons and species picker as LVGL widgets with LVGL touch input. Touch calibration is kept.
- **BREAKING (build):** remove the flipped build (`SCREEN_FLIPPED`, `env:esp32dev_flipped`, `bun upload:flipped`). The firmware has one upright orientation. An upside-down mount becomes a case-design question, not a firmware one.
- Rebuild the procedural scenery (sky/ground, sun/moon, stars, trees, clouds, birds, grass, critters, poop, kite, bubbles, butterfly, sleep Z's) on LVGL's draw API or primitive objects. **LVGL does not remove all drawing code.** These shapes are still described in code, but they no longer handle erasing, clipping, compositing or flicker.
- **BREAKING (descriptor API):** `Biome::treeDraw` changes from `void(TFT_eSPI&, int, int)` to a renderer-agnostic draw-context signature. Only the giraffe uses a tree hook today, since the other five pass `null`. `giraffe.cpp` and `docs/adding-an-animal-agent.md` are updated. Species *data* (geometry, anchors, palettes, props, food, anims) is unchanged.
- **BREAKING (flash layout):** the stock `no_ota.csv` partition table drops the unused second OTA slot to make room for LVGL. NVS stays at the same offset, so saves survive. LittleFS moves, so the first flash after the change needs `bun flash`.
- Remove `src/render/compositor.*`, `restoreBg`, the `skyBand`/canvas/always-rect/occlusion machinery, and the CLAUDE.md invariants they made necessary.
- Start with a measured spike that is a go/no-go gate (flash, heap, frame time) before any production code is migrated.

## Capabilities

### New Capabilities
- `scene-rendering`: what the screen shows and how it updates. Covers the layered scene (world behind, pet, foreground effects in front), transparency, flicker-free motion, day/night appearance, species-swap repaint, and the device's flash and memory budget limits.
- `touch-controls`: the on-screen controls and their touch behavior. Covers the care meters, the five action buttons, the long-press picker, tap routing in every mode (normal, dead, picker), and upright touch mapping.

### Modified Capabilities
None. There are no existing specs in `openspec/specs/`.

## Impact

- **Code:** `src/ui.{h,cpp}`, `src/anim/engine.{h,cpp}`, `src/main.cpp`, `src/render/` (replaced), `src/species/species.h` (`TreeDrawFn`), `src/species/giraffe.cpp` (the only tree hook), and the new `include/lv_conf.h`.
- **Unchanged:** `src/pet.*`, `src/core/sky.*` and `src/io/save.*` stay as they are. `bun native` (43 tests) stays green throughout.
- **Dependencies:** adds `lvgl/lvgl@^9` to the esp32dev `lib_deps` only. TFT_eSPI stays as the SPI flush backend, and XPT2046 and PNGdec stay.
- **Build/flash:** `board_build.partitions = no_ota.csv` (ships with the framework). `tools/prep_sprite.py` `FS_BUDGET` changes in lockstep.
- **Docs:** CLAUDE.md invariants, `docs/architecture.md`, `docs/STATUS.md`, `docs/adding-an-animal-agent.md`, README "Adding an animal".
- **Baseline / fallback:** the compositor build is committed and stable on `main` at `c0568d5`. This change is an experiment on its own branch, and `c0568d5` is the rollback.
