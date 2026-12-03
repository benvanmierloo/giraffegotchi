# Design

## Context

See proposal.md for the motivation. This section covers the facts that constrain the approach.

**Hardware**
- The board is an ESP32-WROOM with no PSRAM, 4 MB of flash, and ILI9341 320×240 over 40 MHz SPI on HSPI.
- Touch is an XPT2046 on VSPI.

**Flash**
- `firmware.bin` is 1,128,784 B against a 1,310,720 B app slot (default table, `app0` = 0x140000). That leaves about 180 KB.
- LVGL core, the software renderer, a few widgets and two fonts will very likely exceed that.
- OTA is not used anywhere in `src/`, so the `app1` slot (another 1.25 MB) is dead space.

**Sprites**
- About 140 palette-64 PNGs, roughly 1.05 MB, sit on LittleFS in six species folders.
- Converting them to LVGL-native binary or C-array images doesn't fit in any format. `RGB565A8` costs 3 B/px, which is 72 KB for one 150×160 pose and about 10 MB for everything. Even `I8` is about 3.4 MB. Runtime PNG decode has to stay.

**LVGL v9.4 facts** (verified in the source on `release/v9.4`)
- Chroma-key image formats are gone. Transparency means an alpha-carrying color format.
- `LV_COLOR_FORMAT_RGB565A8` (a 16-bit color plane followed by an 8-bit alpha plane) is drawn by the software renderer and is supported by its transform (rotation) path.
- `ARGB8565` is marked "not supported by sw renderer yet".
- The bundled lodepng decoder outputs full-frame `ARGB8888` (96 KB per 150×160 pose), which is too heavy here.
- `lv_tft_espi_create(hor, ver, buf, size)` exists as a built-in display driver. `lv_draw_sw_rgb565_swap()` is available for flush byte order.

**Current renderer**
- The current renderer is the **uncommitted** dirty-rect compositor in `src/render/`, with a 320×75 strip canvas, `markDirty`, always/occlusion rects and `blitKeyed`.
- `docs/architecture.md` and `docs/STATUS.md` still describe the older `skyBand` design.
- Current heap usage includes:
  - compositor canvas: about 48 KB
  - pose buffer (`giraffeBuf`, max species): about 48 KB
  - ball sprite: about 13 KB
  - food and dream caches
- The baseline heap is printed at boot by `[comp] setup done: free=… largest8bit=…`.

**Unaffected code**
- `pet`, `sky` and `save` are hardware-free and do not change.
- The only tree hook is `drawAcaciaTree` (giraffe). The other five biomes use `treeDraw = null`.

## Goals / Non-Goals

**Goals:**
- Make LVGL the only code that writes to the panel. No direct `tft.*` drawing remains outside LVGL's flush callback.
- Remove all hand-written compositing: dirty-rect bookkeeping, key-skip blits, byte-swap-in-canvas, `restoreBg`, and the out-of-box/in-box split.
- Meet the behavior in the specs. Pixel-for-pixel parity with the compositor is **not** required. This is an experiment branch, so layout, timing internals and widget look may change wherever LVGL makes things simpler.
- Gate the whole migration on a measured spike.

**Non-Goals:**
- Changing the care model, emotions, save format, day/night math or WiFi/NTP.
- A wholesale rewrite of the millis-driven animation state machines (eat, sleep, daydream, play, kick, clean). By default they keep their timing logic and only set object position, visibility and image source. Moving an individual animation to `lv_anim` is **allowed** wherever it removes code.
- The flipped (180°) build. It is removed, and the firmware has one upright orientation.
- Re-drawing art or changing the art pipeline's output format. PNGs stay palette-64 with a magenta key.
- Visual polish beyond parity, such as new fonts, themes or transitions.
- OTA updates. The OTA slot is dropped (see D2).

## Decisions

### D1. LVGL v9 (`lvgl/lvgl@^9`) as the renderer, TFT_eSPI kept as the flush backend
LVGL provides the retained object tree, dirty-area invalidation, partial-buffer rendering, alpha blending, image rotation and input devices, which is exactly what the compositor reimplements.

- The flush backend is a short custom flush callback over our existing `tft` instance (`startWrite` / `setAddrWindow` / `pushPixels`, with `lv_draw_sw_rgb565_swap` if the byte order needs it).
  - The built-in `lv_tft_espi_create` is **not** used. Its v9.4 source constructs its own `new TFT_eSPI(...)` and calls `begin()`/`setRotation(0)`, which would duplicate the instance and fight our landscape rotation.
  - The proven SPI/HSPI pin config stays untouched.
- *Alternatives:*
  - **LovyanGFX** is still immediate-mode, so we would keep owning compositing.
  - **Game engines** (PixelRoot32, FabGL) are immature and built for tilemap games.
  - **Rust/Bevy** is a full rewrite that still needs a custom renderer.
- *Config:*
  - Single draw buffer: one 320×24 partial buffer (~15 KB). The SPI flush blocks, so a second buffer buys no overlap.
  - `include/lv_conf.h` via `-DLV_CONF_INCLUDE_SIMPLE`, with `LV_COLOR_DEPTH 16`.
  - `LV_USE_STDLIB_MALLOC = LV_STDLIB_CLIB`, so LVGL allocates from the same heap we measure instead of a hidden fixed pool.
  - `LV_USE_LODEPNG 0`, unused widgets disabled, Montserrat 12 and 14 only.
  - `LV_USE_SYSMON`/perf monitor on in the spike only.
  - Tick via `lv_tick_set_cb(millis)`, and `lv_timer_handler()` called once per `loop()`.
  - LVGL is added to the `esp32dev` env only. `env:native` is untouched.

### D2. Stock `no_ota.csv` partition table
`board_build.partitions = no_ota.csv`. It ships with the Arduino-ESP32 framework, so no custom file is needed. It keeps NVS where it is, so saves survive:

| Name | Type | Offset | Size |
|---|---|---|---|
| nvs | data/nvs | 0x9000 | 0x5000 (unchanged) |
| otadata | data/ota | 0xe000 | 0x2000 (unchanged) |
| app0 | app/ota_0 | 0x10000 | 0x200000 (2 MB, was 1.25 MB) |
| spiffs (LittleFS) | data/spiffs | 0x210000 | 0x1E0000 (1.875 MB, was 1.375 MB) |
| coredump | data/coredump | 0x3F0000 | 0x10000 |

- `prep_sprite.py FS_BUDGET` becomes `0x1E0000`. Today it says `0x170000`, which doesn't match the real 0x160000 partition, and this fixes that too.
- The first flash after this needs `bun flash` (partition table, firmware and LittleFS image), because LittleFS moved.
- *Alternative:* the stock `huge_app.csv` has a 3 MB app but only a 0.9 MB filesystem, which is smaller than today's sprites. Rejected.

### D3. Sprites: PNGdec → owned `RGB565A8` RAM buffers wrapped in `lv_image_dsc_t`
We keep PNGdec and decode each line into the color plane (little-endian RGB565, LVGL's native order) and into a parallel alpha plane: 0 where the pixel equals the key `buf[0]`, otherwise 255. The buffer is then exposed as an `lv_image_dsc_t` (`cf = RGB565A8`, `stride = w*2`) and shown in an `lv_image`.

- The pose buffer stays a single allocation sized once for the largest species (AD-13 is unchanged: no realloc on swap).
- A writer re-decodes into it and then calls `lv_image_cache_drop(&dsc)` + `lv_obj_invalidate(petImg)`.
- The one-pose-writer-per-frame priority (`dead > kick > tic > emotion`) stays in the anim engine. It is still the right rule, just no longer a compositing hazard.
- The magenta key becomes a decode-time detail with real alpha after decode. `prep_sprite.py` is unchanged, and so are the LANCZOS, re-harden and no-dither rules.
- The hot sprites (pose, food, dream object, ball) use explicit owned buffers rather than a custom LVGL image decoder plus image cache. That keeps memory predictable and avoids re-decoding the pose whenever grass behind its legs invalidates the pet area every frame.
- *Alternatives:*
  - **lodepng:** ARGB8888, 96 KB per pose, plus a cache copy.
  - **ARGB8565:** not drawable by the SW renderer.
  - **Keeping RGB565 and drawing the key by hand in a draw callback:** this is the hand compositing we're removing.

### D4. Scene = one "backdrop" object with a draw callback, plus pooled objects for movers
- **Static and biome-driven layers** (sky/ground split at `horizonY`, stars, trees, grass) are drawn by a single full-screen `lv_obj` in its `LV_EVENT_DRAW_MAIN` handler using `lv_draw_rect`/`lv_draw_line`/`lv_draw_triangle`/`lv_draw_arc` on the event's layer. LVGL hands it the clip area. Grass sway invalidates only the blade areas (`lv_obj_invalidate_area`).
- **Movers** (sun/moon, 2 clouds, 3 birds, fireflies and the wandering butterfly, kite, beach ball, food/glass, sleep Z's, dream bubble, play butterfly/bubbles, poop, clean sparkles) are a **fixed pool of `lv_obj`s created once at boot**. Each is either a small custom-draw object (a primitive shape) or an `lv_image` (a sprite). Moving one is `lv_obj_set_pos` or a flag toggle, and LVGL invalidates the old and new areas automatically. This replaces every `markDirty`/`markMoved`.
- **Z-order** is creation order under the screen, matching the spec's layer list. Foreground objects are created after the pet image, so the food, the dream bubble and the ball cross the pet box with no split code.
- **Species swap:** the backdrop reads the active biome on each draw, so no objects are created or freed. The firefly pool is capped at the existing `MAX_FF = 12`, and unused objects are hidden.
- *Alternative:* one `lv_obj` per grass blade, star or tree. That costs about 100 objects (≈ 100 B+ each) and churns on swap. Rejected in favor of the backdrop callback.

### D5. Renderer-agnostic tree hook
`species.h` stays hardware-free:

```cpp
struct DrawCtx;                                   // opaque; defined in render/
typedef void (*TreeDrawFn)(DrawCtx& dc, int x, int baseY);
```

`render/draw.{h,cpp}` defines `DrawCtx` (it wraps the `lv_layer_t*` and the clip area) and a handful of helpers: `fillRect`, `fillCircle`, `fillTriangle`, `line`. `drawAcaciaTree` moves to these helpers. Future biome art uses the same helpers, so species code never includes LVGL.

### D6. Controls are LVGL widgets with an LVGL pointer input device
- **Meters:** four `lv_bar` + `lv_label`. The indicator color is set per value: the meter's own color, or red below `Pet::LOW_THRESHOLD`. The bar is only updated when a stat changes.
- **Buttons:** five `lv_button`s with the existing labels. The BOOK glyph is a small custom-draw child.
- **Input device:**
  - The `read_cb` wraps XPT2046 with the existing calibration and the `p.z > 0` ghost filter. It is upright only, with no flip inversion. It reports **raw** pressed/released state, with no global debounce. The fast-mash die/revive relies on distinct press edges, and a global release grace would fuse rapid taps into one press.
  - The indev read timer is set to 10 ms (`lv_timer_set_period(lv_indev_get_read_timer(indev), 10)`) to match today's ~100 Hz polling, so short taps aren't missed at LVGL's default 33 ms.
- **Events:**
  - Care actions fire on `LV_EVENT_PRESSED` (press edge, per spec).
  - BOOK uses `LV_EVENT_PRESSED` for read (and for the revive streak while dead).
  - BOOK's hold-to-open-picker keeps today's grace-tolerant tracker (800 ms hold, 160 ms dropout grace, scoped to BOOK only) instead of `LV_EVENT_LONG_PRESSED`. LVGL's long press would be cancelled by the panel-edge flicker the grace exists for.
  - BOOK keeps its deliberately generous target. A transparent hit container sized to today's `BOOK_HIT` (256,182 64×58) holds the visible button. Uniform `ext_click_area` would overlap CLEAN.
  - The fast-tap streak counters move into a shared handler unchanged.
  - Wake-on-tap happens in `read_cb`, so the tap still reaches the widget (per spec).
- **Picker:**
  - The picker is a full-screen container on `lv_layer_top()`, shown and hidden. It holds a 4-column grid of buttons, each with an `lv_image` and the display name, plus a back button.
  - Icons are decoded into RGB565A8 buffers when the picker opens and freed when it closes, so the roughly 74 KB for six 64×64 icons is only held while it's up. If an allocation fails, that tile falls back to name only.
  - The "swapping..." beat is a label on the same layer. The swap stays latched and applied at the top of `loop()` (AD-13). `lv_obj_invalidate(lv_screen_active())` then repaints the new world.
  - Icons are decoded as plain RGB565, with the key pixel replaced by the tile color (the tile background is flat, so no alpha plane is needed). That makes each icon 64×64×2 = 8 KB.
  - While the picker is open the scene is hidden, so icons are decoded **into the existing pose buffer** as an arena. It is 72 KB, which holds up to 8 icons; beyond 8 species the grid paginates.
  - On close, the current pose is re-decoded (`forcePose`). The picker adds **no heap at all**: the steady-state heap is also its worst moment.
  - Grid layout and centering are handled by LVGL's flex/grid layout. The adaptive back-bar math goes away.

### D7. Migration on a branch, behind a measured spike
Work happens on a `lvgl` branch cut from the baseline `c0568d5` (the committed, stable compositor), which is the A/B and rollback build. The spike (task group 2) is a throwaway `env:lvgl_spike` with its own `build_src_filter` (`spike/` dir) using real assets. It never touches `src/`.

Because the spike env uses `no_ota.csv`, flashing it moves LittleFS, so it needs its own `uploadfs`. Going back to the baseline afterwards needs a full `bun flash` on the old table. NVS is untouched either way. Its numbers decide go or no-go:

| Gate metric | Pass threshold | How measured |
|---|---|---|
| Projected firmware size | ≤ 80% of the new 2 MB app slot | `pio run` size report, spike + current firmware delta |
| Free heap after setup (WiFi connected), and again after 6 swaps + picker open/close | ≥ 40 KB at every point | serial `free=` |
| Largest free 8-bit block, same points | ≥ 24 KB | serial `largest8bit=` |
| Busy frame time (pet + swaying grass + moving cloud + rotating ball) | ≤ 40 ms (≥ 25 fps) | LVGL sysmon / `lv_timer_handler` timing |
| Colors and alpha correct, no flicker | visual pass on device | the user watches the spike on the device |

### D8. Asset scope
- The spike uses **panda assets only**. Panda is the default species, and its biome has no tree hook, so the spike doesn't need D5 yet.
- The full migration keeps **all six species**:
  - With `no_ota.csv`, sprites use about 1.05 MB of the 1.875 MB filesystem, so space isn't the constraint.
  - Six species give the swap and picker real coverage.
  - If flash turns out tight anyway, the fallback is to trim the registry to the panda for the experiment and re-add the others before merging.

### RAM budget (estimates, to be replaced by spike measurements)

| Item | Today (compositor) | LVGL plan |
|---|---|---|
| Render canvas / draw buffer | ~48 KB (320×75×2) | ~15 KB (1 × 320×24×2) |
| Pose buffer (max species 150×160) | ~48 KB (RGB565) | ~72 KB (RGB565A8) |
| Beach ball 80×80 | ~13 KB | ~19 KB |
| Food (≈ 40×40) + dream object (64×64) | ~11 KB | ~17 KB |
| LVGL core heap (objects, styles, draw tasks, ~40 objects) | — | ~20–35 KB (estimate) |
| Picker icons (6 × 64×64 RGB565) | decoded per tile | 0 extra (reuses the pose buffer, D6) |
| **Steady-state = worst-case total** | **~120 KB** | **~145–160 KB** |

The roughly +25–40 KB increase is the main risk. Mitigations, in order:
1. Shrink the draw buffer to 320×16.
2. Decode the ball only during kick play.
3. Decode the food and dream objects only while their animation runs.

## Risks / Trade-offs

- **["swapping..." never shows]** The swap runs blocking at the top of the next `loop()`, so the label only appears if LVGL renders first → call `lv_refr_now(NULL)` right after showing the label, before latching.
- **[Heap with WiFi and no PSRAM]** → the spike gate (D7) and the mitigation ladder above. If it still fails, stop and fall back to keeping the compositor. No production code will have changed.
- **[Byte order / color scramble]** (a known CYD gotcha) → the spike verifies `RGB565A8` little-endian decode plus the flush path with a test pattern and a real pose before anything else. If the built-in driver mis-swaps, use the custom flush with `lv_draw_sw_rgb565_swap`.
- **[Pet area re-rendered every frame]** (grass behind the legs sways constantly), which means 150×160 alpha blending per frame → the spike measures it. If it's too slow, gate grass sway behind the pet to every other frame, or limit blade invalidation to strips outside the silhouette.
- **[Partition change wipes LittleFS]** → expected; `bun flash` re-uploads. NVS offset and size are unchanged, so care stats and the active species survive. Verify with a `[save]` trace across the reflash.
- **[Procedural drawing remains]** → accepted. Shapes are still code, but they become stateless draw callbacks that can't flicker or leave trails, which is the part that hurt.
- **[Behavior drift during a multi-group migration]** → each task group ends with an on-device check against the compositor baseline. `bun native` must stay green in every group.
- **[TFT_eSPI 2.5.43 + Arduino core 4.x quirks]** (already patched with `HSPI_HOST`) → unchanged. LVGL only calls TFT_eSPI through flush.

## Migration Plan

1. The baseline is `c0568d5` (done). Branch `lvgl` from it.
2. Run the spike. If it passes, continue; if not, write up the numbers and stop.
3. Switch the partition table and bring LVGL up with the scene backdrop and pet image.
4. Add the controls and input device.
5. Add the movers and foreground effects.
6. Port the kick, the picker and swap.
7. Delete the compositor and the direct draw paths, and update the docs and invariants.
8. Soak test, then merge `lvgl` → `main`.

**Rollback:** until the merge, `main` is the rollback. After the merge, `git revert` the merge and `bun flash` (the partition table reverts with it).
