# Tasks

## 1. Baseline and branch

- [x] 1.1 The baseline is committed: the compositor at `c0568d5`, stable and running on the device. Verify: `git log` shows `c0568d5`, and the working tree is clean apart from `.DS_Store` and `openspec/`.
- [x] 1.2 Record baseline numbers from the compositor build into `openspec/changes/migrate-render-to-lvgl/baseline.md`:
  - firmware size from `pio run`
  - `free=… largest8bit=…` with WiFi connected (the `[comp] setup done` line)
  - loop period during kick play

  Verify: the file has all three values.
- [x] 1.3 Create the `lvgl` branch from `c0568d5`. Verify: `git branch --show-current` prints `lvgl`.

## 2. Spike (go/no-go gate, throwaway, no `src/` changes)

- [x] 2.1 Add `env:lvgl_spike` to `platformio.ini`:
  - `lvgl/lvgl@^9`, `-DLV_CONF_INCLUDE_SIMPLE`
  - `build_src_filter = -<*> +<../spike/>`
  - `board_build.partitions = no_ota.csv` (design D2)

  Add a minimal `include/lv_conf.h` (16-bit, clib malloc, lodepng off, sysmon on). Verify: `pio run -e lvgl_spike` builds, and `bun native` still passes 43 tests.
  Note: the spike's partition table moves LittleFS. Flash it with `pio run -e lvgl_spike -t upload` **and** `-t uploadfs`. Going back to the baseline afterwards needs a full `bun flash`.
- [x] 2.2 In `spike/main.cpp`, bring up LVGL with a custom flush over our own `TFT_eSPI tft` (HSPI, upright landscape `setRotation(1)`, not `lv_tft_espi_create`), one 320×24 draw buffer, and `lv_tick_set_cb(millis)`. Draw an RGB test pattern. Verify on device: red, green and blue bars show the correct colors. If they're swapped, add `lv_draw_sw_rgb565_swap` in the flush and re-check.
- [x] 2.3 Add a PNGdec → RGB565A8 decoder (key `buf[0]` → alpha 0), and show `data/panda/happy.png` as an `lv_image` (the spike uses panda assets only, per design D8) over a two-color sky/ground backdrop. Verify on device: no magenta, no fringe, and the sky shows through around the silhouette.
- [x] 2.4 Add a busy scene: 24 swaying grass lines invalidated every frame behind the pet, a moving cloud object crossing behind the pet, an 80×80 sprite rotating in front (the beach ball, or any 80×80 panda asset if the panda has no ball), and WiFi connected. Verify on device: no flicker. Log frame time and `free`/`largest8bit` to serial.
- [x] 2.5 Simulate the worst moments:
  - decode the panda `icon.png` six times as RGB565 into the pose buffer as an arena (picker, design D6), then re-decode the pose
  - do 6 decode/free cycles of a food-sized buffer (swaps)

  Verify: serial logs `free`/`largest8bit` after each step, and none drops below the gate.
- [x] 2.6 Record the spike results against the D7 gate table in `baseline.md`:
  - projected firmware size
  - free heap and largest free block
  - busy frame time
  - visual pass

  Verify: each row is marked pass or fail. **If any row fails after trying the D7 mitigation ladder, stop here and report to the user. Do not start group 3.**

## 3. Partitions and LVGL bring-up in the real firmware (scene backdrop and pet)

- [x] 3.1 Set `board_build.partitions = no_ota.csv` in `env:esp32dev`, and set `tools/prep_sprite.py FS_BUDGET = 0x1E0000`. Verify: `bun prep` reports all six species within the budget, and `pio run` shows the 2 MB app slot.
- [x] 3.2 Add LVGL to the `esp32dev` `lib_deps` (not native), keep the `include/lv_conf.h` from the spike (sysmon off), and remove the spike env and `spike/`. Verify: `bun compile` succeeds and `bun native` passes 43 tests.
- [x] 3.3 Create `src/render/sprite.{h,cpp}`: the PNGdec → RGB565A8 decode into owned buffers plus `lv_image_dsc_t` wrappers. Replace `renderSpriteToBuffer`/`renderPoseToBuffer`/`renderGiraffeToBuffer`. The pose buffer is allocated once at max-species size (RGB565A8). Verify: `bun compile` succeeds, and grep shows no remaining `g_buf` byte-swap code.
- [x] 3.4 Replace `tft` init and `compositor::begin` in `setup()` with LVGL display init (upright `setRotation(1)` only). Create the backdrop object (sky/ground split at `horizonY`, from the biome palette) and the pet `lv_image`. The anim engine's pose writers call `lv_image_cache_drop` + `lv_obj_invalidate` after a decode. Verify on device: the pet shows over its biome, and the idle rotation and tics change pose with no flash.
- [x] 3.5 Run `bun flash` and confirm saves survive the repartition. Verify: the `[save]` serial trace after boot shows the pre-flash stats and active species.
- [x] 3.6 Remove the flipped build: `env:esp32dev_flipped` in `platformio.ini`, the `upload:flipped` script in `package.json`, every `#ifdef SCREEN_FLIPPED` in `src/`, and the `SCREEN_FLIPPED` mentions in CLAUDE.md, `docs/architecture.md` §7 and the README. Verify: `grep -rn SCREEN_FLIPPED src docs CLAUDE.md README.md platformio.ini package.json` returns nothing, and `bun run help` no longer lists `upload:flipped`.
- [x] 3.7 Update `docs/development-guide.md` (partition table, first `bun flash` after it, `FS_BUDGET`) and the CLAUDE.md magenta-key invariant. The key becomes decode-time only, with real alpha after decode. Verify: the docs mention the 2 MB/1.875 MB split and no longer claim render-time key-skip.

## 4. Controls and input

- [x] 4.1 Add the LVGL pointer indev wrapping XPT2046:
  - the existing `TS_MIN/MAX` calibration and the `p.z > 0` ghost filter (upright only)
  - **raw** press state, with no global debounce
  - wake-on-tap in `read_cb`
  - the read timer set to 10 ms

  Verify on device: tapping each corner hits the control under the finger.
- [x] 4.2 Replace `drawMeters` with four `lv_bar` + label widgets: own color, red below `Pet::LOW_THRESHOLD`, updated only on change. Verify on device: let Hunger decay below the threshold and the bar turns red; FEED and it returns to green at the new length.
- [x] 4.3 Replace `drawButtons` and the `Rect` hit-tests with five `lv_button`s (BOOK has a custom-draw glyph). Care actions fire on `LV_EVENT_PRESSED`. BOOK sits in a transparent hit container matching today's `BOOK_HIT` (256,182 64×58). It uses `PRESSED` for read and the revive streak, and keeps the existing 800 ms hold tracker with its 160 ms grace, scoped to BOOK only, for the picker (stubbed until group 7). Move the fast-tap die/revive streak logic into the shared handler. Verify on device:
  - each button triggers its action on press
  - 6 care taps mashed as fast as possible kill the pet (every tap counted)
  - 6 BOOK taps mashed as fast as possible revive it without opening the picker
  - a held BOOK at the panel edge opens the picker despite flicker
  - a tap while dimmed both wakes the screen and acts
- [x] 4.4 Remove `FEED_BTN`..`BOOK_BTN`, the `BOOK_HIT` hit-test (its rect now lives in the container) and the raw touch polling from `loop()`. Verify: `bun compile` succeeds and grep shows no `Rect::contains` on button rects.

## 5. Scenery and day/night

- [x] 5.1 Add `render/draw.{h,cpp}` (`DrawCtx` + `fillRect`/`fillCircle`/`fillTriangle`/`line` on `lv_draw_*`). Change `TreeDrawFn` in `species.h` to `void(DrawCtx&, int, int)`, port `drawAcaciaTree`, and keep `species.h` free of LVGL includes. Verify: `bun compile` succeeds, `bun native` passes 43 tests, and the giraffe's acacias render on device.
- [x] 5.2 Draw stars and the grass blades in the backdrop draw callback from the active biome. Grass sway invalidates only the blade areas. Verify on device: grass sways behind the pet's legs and in the open with no flicker.
- [x] 5.3 Create the mover pool at boot: sun/moon, 2 clouds, 3 birds, 12 fireflies, the wandering butterfly. Each is a custom-draw object moved by `lv_obj_set_pos`/hidden flag from `animateScenery`. Remove all `markDirty`/`markMoved` calls. Verify on device: clouds and birds pass *behind* the pet silhouette with no seam at the box edge, and fireflies appear at night.
- [x] 5.4 *(On-device demo-cycle check waived by the user on 2026-12-03; the real night phase was verified on device.)* Port `setSkyPhase` to restyle the backdrop and invalidate the screen, and run the `DAYNIGHT_DEMO=1` build. Verify on device: a full simulated day cycles all 8 phases with correct biome colors, stars and moon at night, and no flicker.
- [x] 5.5 Port poop and clean sparkles to pooled objects. Verify on device: poop appears on the timer, and CLEAN sparkles and removes it.
- [x] 5.6 Update `docs/adding-an-animal-agent.md` and the README "Adding an animal" section for the new `TreeDrawFn`/`DrawCtx` hook. Verify: the docs show the new signature and no `TFT_eSPI` reference in species guidance.

## 6. Foreground effects and kick

- [x] 6.1 Port eat/drink:
  - The per-species food is an `lv_image` over an RGB565A8 buffer.
  - The cache is still keyed on the `FoodItem*`, not the sprite name.
  - The water glass is a custom-draw object, created above the pet.

  Verify on device: FEED drops each species' own food to the mouth in front of the face, and DRINK drains the glass. A species with no food file runs the animation without crashing.
- [x] 6.2 Port sleep Z's, play butterfly and bubbles as foreground objects. Verify on device: night sleep shows rising Z's beside the head, and PLAY's butterfly and bubbles appear in front of the pet.
- [x] 6.3 Port the daydream bubble (cloud + dream-object image) as one foreground object. Delete `composeDaydreamDirect`/`eraseDaydreamDirect` and the occlusion rect. Verify on device: the bubble spans open sky and pet area as one piece, and it leaves no residue when it ends.
- [x] 6.4 Port the kick:
  - The ball is an `lv_image` (RGB565A8) with `lv_image_set_rotation`, moved along the existing path.
  - Kick poses go through the pose writer.
  - Delete `drawBallDirect`/`drawBallCanvas`/`eraseKickBall` and the `swapBytes` wraps.

  Verify on device: the ball rolls in, rests, and is volleyed, spinning, as one continuous object across the pet box with no trail on the grass.
- [x] 6.5 *(On-device check waived by the user on 2026-12-03.)* Port the kite to a custom-draw object at y32. Verify on device: the kite swoops in the open upper sky and is fully erased afterwards.

## 7. Picker and species swap

- [x] 7.1 Build the picker on `lv_layer_top()`: 4-column grid of buttons (icon `lv_image` + display name) and a back button. On open, the scene is hidden and the icons are decoded as RGB565 (key → tile color) into the pose buffer as an arena, with pagination beyond 8 species. On close, the current pose is re-decoded. Verify on device:
  - long-press BOOK opens the picker with all six icons
  - back returns to the unchanged scene with the correct pose
  - `free` is the same while the picker is open and after it closes (serial log). *Amended: the picker is built on open and deleted on close, so `free` is ~10 KB lower while it is open and returns to the pre-open value after it closes.*
- [x] 7.2 Wire tile taps to show the "swapping..." label, call `lv_refr_now(NULL)` so it actually renders, and latch the swap applied at the top of `loop()`. Re-point the pet/food dsc sizes and invalidate the screen. Verify on device, swapping through all six species:
  - each shows only its own biome, sprite and food
  - `[swap]` traces are clean
  - per-species stats are restored
- [x] 7.3 Update the CLAUDE.md picker invariant: icons are decoded into the pose-buffer arena while the picker is open (≤ 8 per page), and the layout uses the LVGL grid. Verify: the CLAUDE.md picker bullet matches the code.

## 8. Remove the old renderer

- [x] 8.1 Delete `src/render/compositor.*`, `restoreBg`, `drawScene`/`drawSceneLayers`, `drawPetLayers`, `blitKeyed`, and every remaining direct `tft.` draw call outside the LVGL flush. Verify: `bun compile` succeeds, and grep finds no `tft.fill`/`tft.draw`/`pushSprite`/`TFT_eSprite` in `src/` outside the flush and display init.
- [x] 8.2 Rewrite the render-related CLAUDE.md invariants and sections. Remove `pushImage` freeze, `restoreBg`, the box split and readRect, and update the "one pose writer" wording. Add the LVGL rules: no direct panel draws, objects created once, invalidate after a buffer rewrite. Verify: every CLAUDE.md invariant names code that still exists.
- [x] 8.3 Rewrite `docs/architecture.md` §1/§3/§6 and `docs/STATUS.md` §3 for the LVGL renderer (object tree, backdrop callback, pooled movers, RGB565A8 sprites). Verify: no doc references `skyBand`, `compositor::` or `blitKeyed`.

## 9. Integration soak

- [x] 9.1 Run the full spec walkthrough on device. Cover every scenario in `specs/scene-rendering` and `specs/touch-controls`, ticking each off in `baseline.md` against the compositor baseline. Verify: all scenarios pass.
- [x] 9.2 *(Waived by the user on 2026-12-03 after on-device sign-off. Serial-driven run instead: all actions + 7 swaps, heap flat at 75.8 KB free / 15.8 KB largest.)* Run a soak of at least 30 minutes with WiFi on, cycling all species and every care/play action, logging `free`/`largest8bit` every minute. Verify: no reboot or freeze, and the free heap is stable (no downward trend) in the serial log.
- [x] 9.3 Validate the change with `openspec validate migrate-render-to-lvgl --strict` and confirm `bun native` passes. Verify: both commands exit 0.

## Workflow follow-up

- After the user's on-device sign-off, merge `lvgl` → `main` (only when asked) and archive this change.
