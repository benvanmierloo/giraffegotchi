# Architecture — Giraffegotchi

_Updated 2026-12-03 — as-built after the swappable-animals refactor (Epics 1–5) and the LVGL renderer migration (branch `lvgl`)._

The giraffe is no longer hardcoded: it's **one data descriptor in a registry**, and animals
are switched on-device. Render and animation read the *active* descriptor, so a new animal is
data, not a code fork. The authoritative invariants are the architecture spine
(`_bmad-output/planning-artifacts/architecture/.../ARCHITECTURE-SPINE.md`, AD-1..15); this doc
is the as-built summary. See [STATUS.md](./STATUS.md) for rendering internals.

## 1. Layers (one-way dependencies)

```
main  →  { render, anim, species, core }  →  hardware libs
              anim/pet_view → { render/sprite, rig }   (rig → LVGL only)
```

| Layer | Files | Role |
|---|---|---|
| **core** | `pet.{h,cpp}`, `core/sky.{h,cpp}` | Pure logic, no hardware. `pet` (left at `src/pet.*` — already clean) = meters/emotions/decay/night-sleep. `sky` = solar/phase math. Compiles + unit-tests under `env:native`. |
| **species** | `species/species.h`, `species/registry.{h,cpp}`, `species/<animal>.cpp` | The `Species`/`AnimSpec`/`Biome`/`FoodItem` **data types** + the registry + each animal as a data file. Hardware-free (a `struct DrawCtx` forward-decl only, for the biome tree-hook pointer). |
| **anim** | `anim/engine.{h,cpp}`, `anim/pet_view.{h,cpp}` | Species-agnostic animation engine: the emotion-base pose floor, idle rotation/tics, the foreground effect pool (eat/sleep Z's/daydream/bubbles/butterfly), per-species food. Reads the active descriptor; shows/hides/moves pooled LVGL objects; never touches the panel. **`pet_view`** is the one seam every pose write goes through: it branches on `activeSpecies().parts` to a sprite decode into the pose buffer or to the pet rig. |
| **rig** | `rig/part_set.h`, `rig/pet_rig.{h,cpp}`, generated `art/<species>_parts.{c,h}` | The pet rig (pet-parts-rig): an animal with a part set is drawn from separate parts (body, head, eyes, mouths, extras) as one transparent container + slot `lv_image`s created once; breathing, blink, eye-follow, mouth-on-touch, proportions. LVGL + libc only (no Arduino), so the Mac simulator (`tools/sim/`) builds the same files. Its RAM-tier parts live in the **pose buffer, reused as the parts arena** (no new heap); the rest draw from flash. |
| **render** | `ui.{h,cpp}`, `render/{display,draw,sprite}.{h,cpp}`, `include/lv_conf.h` | **LVGL 9.6 is the only renderer.** `ui` builds the scene object tree (biome sky/ground/stars/trees/grass layers, sun/moon, clouds, birds, critters, poop) + the meters/buttons, and holds the procedural art; sole writer of `SKY_COLOR`/`GROUND_COLOR` + the sky-phase id. `render/display` = LVGL display over TFT_eSPI (the only code that writes pixels to the panel). `render/draw` = `DrawCtx` + clip-culling primitives + `obj`/`show` helpers. `render/sprite` = PNG → RGB565A8 decode into owned buffers. |
| **io** | `io/save.{h,cpp}` | NVS persistence: per-species care blocks + the active-species id. |
| **orchestration** | `main.cpp` | `setup`/`loop`, timing, LVGL touch indev, WiFi/NTP driver, the **active-species pointer + atomic swap**, backlight, the picker UI. |

## 2. The species descriptor (single source of animal truth — AD-11)

`Species` (in `species.h`) carries **everything** animal-specific, so no giraffe-ism leaks into
render/anim/main:

- `name` (internal id / asset key), `displayName` (picker label), `assetFolder`.
- `geom` — `w,h,x,y` + `horizonY` (buffers are sized from this; nothing assumes 150×160).
- `anchors` — mouth / food-drop / sleep-Z / daydream positions.
- `caps` — `Capability` flags (CAP_KITE/CAP_KICK): opt-in signature moves.
- `anims` — `AnimSet` (idle rotation + variable-length tics).
- `biome` — `Biome` (8-phase palette table + grass/stars/trees/fireflies + a tree draw-hook).
- `food` — optional `FoodItem` (sprite + size); absent → the drawn apple.
- `icon` — picker icon pose name (absent → name-only tile).

The registry (`registry.cpp`) holds the `SPECIES[]` list; `main` is the only module that swaps
(`setActiveSpecies`), everyone else reads `activeSpecies()`.

## 3. Runtime shape (single-threaded `loop()`, ~5 ms `delay` + LVGL)

```
loop():
  apply latched species swap  (top of loop only — AD-13; lv_refr_now first so "swapping..." shows)
  pet.update(dt)              (skipped while dead)
  updateDayNight() [1/min]    (recompute sun pos + phase; setSkyPhase indexes the ACTIVE biome)
  BOOK hold -> picker         (grace-tolerant tracker; the tap/press events come from LVGL buttons)
  picker modal (if open): lv_timer_handler() + return (scene hidden, frozen)
  ui::animateScenery()        (move pooled movers / sway grass; LVGL redraws only what changed)
  anim engine: resolve the one pose writer this frame (dead > kick > tic > emotion — AD-5)
  anim::show*()               (position/show/hide the pooled foreground effects)
  meters / poop update on change · save::tick(now) (throttled ≤ once / 5 s)
  lv_timer_handler()          (indev read -> button events, then render what's invalid)
```

**The scene is an LVGL object tree**, created once at boot and only moved / shown / hidden /
invalidated afterwards (`draw::obj`, `draw::show`). Back to front:

```
screen
├─ scene root (ui::sceneRoot — hidden while the picker is up)
│   ├─ sky layer      custom draw: sky / ground split at horizonY, stars
│   ├─ celestial      sun/moon (moved along the arc)
│   ├─ trees layer    custom draw: biome tree hook per TreePos
│   ├─ clouds ×2, birds ×3, fireflies ×12, wandering butterfly, poops ×4   (pooled movers)
│   ├─ grass layer    custom draw: swaying blades (behind the pet, so they show around its legs)
│   ├─ pet            lv_image bound to the pose buffer (sprite species)
│   ├─ pet rig        container + 15 slot lv_images (parts species; hidden otherwise)
│   ├─ foreground pool  food image, apple, glass, sleep Z's, dream cloud+image, play butterfly, bubbles
│   └─ ball (rotating lv_image), kite, clean sparkles
├─ controls: 4 × (label + lv_bar meter), 4 × lv_button + BOOK hit container (256,182 64×58)
└─ lv_layer_top: the animal picker (built on open, deleted on close)
```

- **Custom-draw layers** (sky, trees, grass, and each small procedural mover) draw in
  `LV_EVENT_DRAW_MAIN` through `DrawCtx` + the `draw::` primitives. LVGL calls them once per
  invalidated area per 24-row chunk, so every primitive **culls against the clip area**
  (spike: 185 ms → 45 ms busy frame). No hand-compositing: LVGL clips, blends and orders.
- **Pooled movers/effects**: a fixed pool created at boot; "animating" = `lv_obj_set_pos` or a
  hidden-flag toggle (LVGL invalidates old + new areas). Foreground objects are created after the
  pet, so they cross the pet's area with no split code.
- **Sprites** are PNGs decoded by PNGdec into owned **RGB565A8** buffers (colour plane then alpha
  plane, 3 B/px) wrapped in an `lv_image_dsc_t`; the key colour becomes alpha 0 at decode time.
  A rewrite goes through `sprite::decode` (`lv_image_cache_drop` + re-set src + invalidate).
- **Display**: one 320×24 partial draw buffer (15 KB), blocking SPI flush via TFT_eSPI
  (`setSwapBytes(true)`), millis() tick, `LV_DEF_REFR_PERIOD` 33 ms.
- **Touch**: an LVGL pointer indev over the XPT2046 — raw pressed/released (no debounce, the
  fast-mash die/revive needs distinct press edges), read timer 10 ms, wake-on-tap inside the read
  callback so the tap still reaches the widget. Care actions fire on `LV_EVENT_PRESSED`.
- **Boot order**: pose buffer allocated first (largest block), then WiFi/NTP (`syncTime`, driver
  needs the heap), then LVGL init + object tree.

## 4. Live species swap (AD-13)

A swap request is **latched** and applied at exactly one point — the top of `loop()`, before
`pet.update()` — as an atomic sequence, so no frame straddles two species:

1. cancel all in-flight animations + reset pose state,
2. `save::captureActive` (animal A's stats), switch species, re-place the pet image at the new
   geometry (the pose buffer is allocated **once at the max species size** in `setup`, never
   reallocated — this avoids the 2×-buffer heap peak that would otherwise fail/fragment),
3. `save::loadActive` (animal B's own stats), decode B's sprites + reset anim indices,
4. restyle from B's biome (`setSkyPhase`, `ui::onSpeciesChanged`) + invalidate the scene (the layers
   read the active biome on each draw, so no objects are created/freed), then persist.

Triggered by the on-device picker (long-press BOOK → grid → tap). A dev serial trigger exists
behind `-DDEBUG_KEYS` only.

## 5. Persistence (AD-8)

NVS namespace `"giraffe"`, key `"pet"`. Versioned blob (`SAVE_MAGIC = 0x69`):
`{ magic, activeIdx, CareBlock[MAX_SP] }` where `CareBlock = { hu, th, fn, hy, poop, dead }`.
On boot the active id is validated against the registry (unknown → default species, no
boot-loop); each animal's block is independent (FR12). Restore is as-is (no decay advance).
Throttled ≤ once / 5 s, plus immediate writes on swap/die/revive.

## 6. Key invariants (keep true)

1. **core stays hardware-free** — `pet`/`sky`/`care`/`text` and `rig/expression` compile under `env:native`; 62 tests are the safety net.
2. **No species-specific literal outside the descriptor** (paths, geometry, anchors, palette, props).
3. **Magenta `0xF81F` is the transparency key in the PNGs**, never inside a silhouette — consumed at **decode time only** (`render/sprite.cpp`: first pixel = key → alpha 0 in the RGB565A8 buffer); real alpha afterwards. Keep `prep_sprite.py MAGENTA_RGB` in lockstep.
4. **No direct panel draws** — only the LVGL flush in `render/display.cpp` writes pixels. Objects are created once at boot (the picker, built on open, is the one exception) and only shown/hidden/moved.
5. **One pose writer per frame** by priority `kick > tic > emotion` (AD-5), always through `pet_view` (the only caller of `sprite::decode*` for the pet). `Species::parts` selects the renderer (rig vs whole-pose sprite); away = `pet_view::setVisible(false)`. For a parts species the pose buffer is the rig's parts arena: never decode a pose into it, and anything that borrows it (the picker) ends with `pet_view::restoreAfterArena()`. Foreground effects are separate LVGL objects in front of the pet and never touch the pose buffer.
6. **Custom draw callbacks cull every primitive against the clip area** (`draw::` helpers do); after rewriting a sprite buffer `lv_image_cache_drop` + re-set src (`sprite::decode`).
7. **Heap is tight (no PSRAM)** — no per-frame/per-animation big mallocs (the daydream borrows the kick-ball buffer); an LVGL assert logs `[lv-assert]` and restarts. Pose buffer (RGB565A8) allocated first at boot at max species size; WiFi/NTP runs before LVGL init.
8. **Display on HSPI, touch on VSPI** — separate buses; upright only.
9. **Every animal defines its own food + biome** (project rule — no drawn-apple fallback, no borrowed world). A missing food sprite safely no-ops, so a descriptor can ship before its food art.
10. **The food-sprite cache keys on the `FoodItem*`, not the sprite name** (`engine.cpp` `s_foodItem`). Identical `"food"` string literals pool to one pointer across translation units, so keying on the name shows the previous species' food after a swap.
11. **Picker icons are fixed 64×64** (`sprite::decodeOpaque` copies each line at native width — no scaling). Built on `lv_layer_top()` on open, deleted on close (~11 KB while up); scene hidden; icons decoded as opaque RGB565 (key → tile colour) into the pose-buffer arena (8 KB each, ≤ 8 per page, "more" paginates); on close the pose is re-decoded (`sprite::reload`). LVGL flex 4-column row-wrap grid.

## 7. Hardware (pinout)

| Function | Pin(s) | Bus |
|---|---|---|
| Display (ILI9341) | MISO 12, MOSI 13, SCLK 14, CS 15, DC 2, RST -1, BL 21 | HSPI |
| Touch (XPT2046) | IRQ 36, MOSI 32, MISO 39, CLK 25, CS 33 | VSPI |
| Backlight PWM | GPIO 21 via `ledc` ch 0, 5 kHz, 8-bit | — |
| Speaker (unused) | GPIO 26 | — |

Touch is calibrated with raw bounds `TS_MINX/MAXX/MINY/MAXY`; the display is upright (`setRotation(1)`, 320×240) — there is no flipped build.

## 8. Art pipeline (AD-14)

Per-species folders on LittleFS (`data/<species>/`, identical filenames). `tools/prep_sprite.py`
keys transparent source → magenta, aligns frames, despeckles, sizes by asset type, and reports
the flash budget (fails if over: `FS_BUDGET = 0x1E0000`, the 1.875 MB LittleFS partition of `no_ota.csv`). See the
[development guide](./development-guide.md) and the README's "Adding an animal".
