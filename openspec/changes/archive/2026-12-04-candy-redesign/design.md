# Design

## Context

See proposal.md for the motivation. The specs are `specs/ui-theme`, `specs/visual-feedback` and the `touch-controls` delta. This section covers only the state of `main` that shapes the approach.

**Rendering on `main` today**
- The renderer is LVGL 9. `src/ui.cpp` builds the scene once at boot as an object tree under `ui::sceneRoot()`: sky, sun/moon, trees, clouds, birds, fireflies, butterfly, poop, grass.
- `main.cpp` then adds the pet image, the anim foreground, the ball, the kite and the clean sparkles.
- Objects are created once and only moved, shown or invalidated afterwards.
- Custom drawing goes through `render/draw.h` (`DrawCtx`, `draw::fillRect`/`fillCircle`/…), with clip culling.

**Controls on `main` today**
- `ui::buildControls()` (`src/ui.cpp`) makes four `lv_bar` meters with Montserrat letters and five 60×38 rounded-rect buttons.
- BOOK sits in a transparent 64×58 hit container (`BOOK_HIT`) that forwards its pressed state to the visible button. `main.cpp` hit-tests `BOOK_HIT` for the hold-to-picker.
- `main.cpp` wires all five buttons to one `onButton` handler on `LV_EVENT_PRESSED`.
- The picker (`buildPicker`) is built on `lv_layer_top()` on open and deleted on close.

**Configuration (`include/lv_conf.h`)**
- Only Montserrat 12 and 14 are enabled.
- Widgets: image, label, button and bar only.
- Draw formats: RGB565, RGB565A8 and A8. ARGB8888 is off.
- No image decoders and no image cache.

**Budgets**
- **Flash:** `firmware.bin` is 1,312,432 B in a 2 MB app slot (`no_ota.csv`). `pet-parts-rig` and `parts-all-animals` will add about 57 KB per animal of const parts.
- **Heap:** about 250–310 KB free after boot in the spike. There is no PSRAM.
- **Display:** 40 MHz SPI. A full-screen flush is costly, so effects must stay small and local.
- **Time:** time sync is one-shot at boot (`syncTime`). If it fails, `s_timeSynced` stays false and the date is unknown.

**Dependency on `pet-parts-rig`:** it brings `PetRig` (from the spike `spike/shared/pet_rig.*`). Its body, head and face parts move, scale (baby ↔ grown-up) and breathe each frame. The spike has no head-anchor accessor yet; this change needs one (D7).

## Goals / Non-Goals

**Goals:**
- One theme module that owns every colour, style and font used by the controls. Nothing else hard-codes control colours.
- Controls and effects are data- and list-driven, so `kind-care-rules`, `play-and-games`, `hatch-and-grow` and `grove-and-rooms` add actions, banners, bursts and slot text without touching these modules.
- No runtime allocation for effects. Everything is created at boot, like the existing scene.
- Each story ships alone and is verified on the device. The rig-dependent work (bubble anchoring to the rig) is last.

**Non-Goals:**
- A themed or gradient sky; the biome keeps owning the sky (D3).
- Layered effects: animated opacity or scale on composite widgets, full-screen fades, blur.
- Persisting "banner already shown today" across restarts. That would need a save-format change, and `kind-care-rules` owns the next save version.
- Changing `scene-rendering` requirements.

## Decisions

### D1. Theme module and palette
**Module:** new `src/ui/theme.{h,cpp}` owns:
- the palette (as `lv_color_t` built from hex);
- a handful of shared `lv_style_t` objects (top bar, button base, button pressed, button latched, bubble, banner, picker panel/tile);
- the three fonts;
- `theme::setNight(bool)`, which recolours the night-variant styles and calls `lv_obj_report_style_change(&style)`. Every object using a style restyles in one go, with no per-object loop.

Styles are created once in `theme::init()` before any control is built.

**Palette** (from the mock's CSS):

| Token | Hex | Use |
|---|---|---|
| `pink` | `#ffb3d9` | light candy surfaces, picker tiles |
| `pinkDeep` | `#e2408c` | banner, accents |
| `pinkShadow` | `#a8205e` | banner rim |
| `heart` | `#ff4f9a` | filled hearts |
| `mint` | `#c9f5d6` | FEED button, tiles |
| `mintDeep` | `#1b7a51` | rims on mint |
| `sun` | `#ffd23f` | BOOK button, badge |
| `sunInk` | `#5a3d00` | badge text |
| `cream` | `#fff8fc` | top bar (day), picker panel |
| `white` | `#ffffff` | bubble |
| `ink` | `#2e1729` | text |
| `navy` | `#141d45` / `#2f4a86` | night top bar / night accents |
| `nightText` | `#fbe9f4` | text on navy |

**Button colours for today's five actions:**
- FEED: mint `#c9f5d6`
- DRINK: sky `#cdeeff`
- PLAY: pink `#ffd0e7`
- CLEAN: lavender `#e9dcff`
- BOOK: sun `#ffd23f`

Each button's rim is `lv_color_darken(bg, LV_OPA_20)`.

**Why a module of shared styles rather than LVGL's theme API:** `LV_USE_THEME_SIMPLE` is on but tiny. A custom `lv_theme_t` apply-callback would style every object, including the scene's custom-draw objects, which must stay unstyled. Explicit shared styles keep it opt-in and cheap.

**Night switch:** it is driven from `setSkyPhase()`. `theme::setNight(p == PHASE_DUSK || p == PHASE_NIGHT)` is called next to the existing repaint, so the chrome flips in the same frame as the sky.

### D2. Font: Fredoka, converted to LVGL bitmaps
- **Source:** Fredoka (SIL OFL 1.1), one static weight (SemiBold). Google Fonts ships Fredoka as a variable font; `lv_font_conv` needs a static instance, so take the `static/Fredoka-SemiBold.ttf` file.
- **Vendoring:** the TTF and `OFL.txt` go in `assets/fonts/`, so builds and regeneration need no network.
- **Sizes:** three sizes, 4 bpp, uncompressed (no per-glyph decode cost).
- **Glyph range** `0x20-0x7E,0xC0-0xFF,0x2018-0x2019`, 161 glyphs:
  - printable ASCII;
  - the whole Latin-1 letter block À–ÿ, which covers Dutch and French (é ë è ê ï í ö ó ü ú á à ç and capitals) and names such as Zoë or Inès;
  - the curly quotes ‘ ’.

  The whole block is taken rather than a hand-picked list, because it costs only about 15 KB more and a missing letter in a name is a visible bug. No € and no other symbols.

  | Font | Size | Used for |
  |---|---|---|
  | `fredoka_12` | 12 px | age line, badge, small labels |
  | `fredoka_14` | 14 px | name, bubble text, picker names, default |
  | `fredoka_20` | 20 px | banner |

  The mock uses 8, 9, 11, 13 and 17 px. On a 2.8" panel at about 143 PPI, anything under 12 px is hard for a child to read, so those collapse upward.
- **Generation:**
  - Command: `bunx lv_font_conv --font assets/fonts/Fredoka-SemiBold.ttf -r 0x20-0x7E,0xC0-0xFF,0x2018-0x2019 --size N --bpp 4 --no-compress --format lvgl --lv-include lvgl.h -o src/ui/fonts/fredoka_N.c`.
  - It is wrapped in a `bun run fonts` script.
  - The generated `.c` files are committed, so a normal build needs no Node tooling.
- **Config:** `lv_conf.h` sets `LV_FONT_CUSTOM_DECLARE LV_FONT_DECLARE(fredoka_12) LV_FONT_DECLARE(fredoka_14) LV_FONT_DECLARE(fredoka_20)` and `LV_FONT_DEFAULT &fredoka_14`, and turns off `LV_FONT_MONTSERRAT_12/14`.
  - The picker labels switch at the same time (`main.cpp` `label()`), through the theme.
- **Flash cost, estimated:**
  - With 161 glyphs, about 1.7× the ASCII-only count, the fonts take about 10 KB (12 px) + about 14 KB (14 px) + about 22 KB (20 px), roughly 46 KB. Accented capitals have taller boxes, so this rounds up.
  - Removing Montserrat 12+14 saves roughly 20–25 KB.
  - The net change is about +20–25 KB. Tasks 1.2 and 1.6 measure the real number from the `pio run` size line before and after.
- **Alternatives considered:**
  - Keeping Montserrat: not rounded, and not the voted look.
  - `lv_tiny_ttf` runtime rasteriser: TTF in flash plus a glyph cache in RAM, slower draws, and RAM we don't have.
  - Several weights: each size × weight is another bitmap font in flash.
- **Compatibility risk:** `lv_font_conv` output targets the v8 `lv_font_fmt_txt` layout. LVGL 9 accepts it with the `--lv-include lvgl.h` flag, but this must be verified by compiling (task 1.2). If a field mismatches, the fallback is LVGL's own online converter, which emits v9 output, with the same settings.

### D3. Sky stays owned by the biome; palettes are retuned as data
The mock's pastel pink-to-blue gradient sky is not adopted as a global theme sky, for two reasons:
- CLAUDE.md's rule is that every animal defines its own biome, and `scene-rendering` "Day/night appearance" pins the sky to the biome palette.
- A gradient costs per redraw. It would also break the moon's crescent "bite", which is drawn in `SKY_COLOR` (`drawCelestialAt`).

Instead, each `src/species/*.cpp` `Biome::palette[8]` is retuned as data:
- day phases (morning, day, afternoon) become soft pastels of that world's own hue;
- dawn, sunrise, sunset and dusk become warmer pastels;
- night becomes deep navy.

This keeps "biome owns its sky", needs no code change, and needs no spec MODIFY.

### D4. Top bar (`src/ui/hud.{h,cpp}`)
**Geometry:**
- An `lv_obj` at `y = -12`, `h = 38`, full width, radius 12. The top corners sit off-screen, so only the bottom corners show rounded and only 26 px are visible.
- `bg_opa` is `LV_OPA_80` over the sky (the mock uses 75%). Blending happens only within the 320×26 strip, and only when something under it is invalidated.
- It is a screen-level child created after the scene, so it draws over the scene.

**Layout:** a flex row with 6 px padding.
- **Left cluster** (flex-grow 1, min width 0):
  - `name` label: `fredoka_14`, `LV_LABEL_LONG_DOT`, shrinks first;
  - `age` label: `fredoka_12`, hidden when empty;
  - `badge`: a sun-coloured pill with a `fredoka_12` label, hidden when empty.
- **Right cluster** (fixed width):
  - four meter groups, each a 10 px need icon plus four 8 px heart images, 1 px gaps;
  - each group is about 47 px wide, with 6 px between groups, about 206 px in total.
  - The meters never move when slots change. This satisfies the long-name scenario: about 100 px remain for the left cluster.

**API:**
- `hud::setName(const char*)`
- `hud::setAge(const char*)` (null or empty hides it)
- `hud::setBadge(const char*)` (null or empty hides it)
- `hud::setNeeds(uint8_t v[4], uint8_t lowThreshold)`

Until `hatch-and-grow` lands, `main.cpp` sets the name to `activeSpecies().displayName` on boot and on swap.

**Hearts** (the mapping is specified in `touch-controls` "Care meters"): the count is `heartsFor(v) = (v + 24) / 25`, clamped to 0–4. It lives in pure `src/core/hearts.h` (header-only, native-tested). Each heart image's `src` is swapped between the `heart_full` and `heart_empty` icons only when the count changes.

**Low cue:**
- An `lv_anim` on the need icon's `translate_y`: a 0 → −2 → 0 hop, three hops, then a 3 s pause, repeating.
- It starts when `v < lowThreshold` and is deleted (`translate_y` reset to 0) when the need recovers.
- `translate` does not create a draw layer, and the icon is a 10 px image. Cost is negligible.
- `lowThreshold` is passed in from `Pet::LOW_THRESHOLD`, so `kind-care-rules` can change it freely.

### D5. Action bar (`src/ui/actionbar.{h,cpp}`)
**Interface:**
- `struct ActionDef { uint8_t id; const lv_image_dsc_t* icon; uint32_t bgHex; }`
- `actionbar::build(lv_obj_t* screen, const ActionDef* defs, int n, lv_event_cb_t onPress)`
- `actionbar::setLatched(id, bool)`
- `actionbar::setIcon(id, const lv_image_dsc_t*)`, used by the context slot
- `actionbar::hitRect(id) -> Rect`

`n > 6` logs `[actionbar] too many actions (n), showing 6` and builds six.

**Each slot:**
- A transparent clickable **hit container**, `x = i*320/n`, `w = 320/n`, from `y = 196` to the bottom edge (`h = 44`). Every species' pose box ends at y 194 (`geom.y + geom.h`), so the strip never reaches the pet's feet. It carries `user_data = id` and fires `onPress` on `LV_EVENT_PRESSED`.
- Inside it, a non-clickable 36 px **circle**: `radius = LV_RADIUS_CIRCLE`, `bg = bgHex`, a 3 px bottom-only border (`border_side = LV_BORDER_SIDE_BOTTOM`) in the darkened rim colour, and a centred 20 px icon image.
- The circle's centre is at `y = 218` (4 px above the bottom edge, as in the mock).
- **Pressed:** forwarded from the container, as `bookPressStyle` does today for every button. The circle gets `translate_y +2`, a 1 px rim and a darkened bg.
- **Latched** (`LV_STATE_CHECKED`): a 3 px white outline with `outline_pad 1`.

This generalises today's BOOK-only hit-container trick to every button. That covers the "generous touch areas" requirement, and the old flaky-edge reason for BOOK still holds. The containers tile the row exactly, so they never overlap.

**`main.cpp` changes:**
- `ui::Btn` and `onButton` stay keyed by the same ids.
- `BOOK_HIT` is replaced by `actionbar::hitRect(BTN_BOOK)` in the hold-to-picker check.
  - With five actions, BOOK's rect is x 256–320, y 196–240.
  - With six (after story 9), it is x 267–320.
  - Both are close to the old 256/182/64/58.
- The list lives in `main.cpp` as a `static const ActionDef ACTIONS[]`. Later changes edit that table.
- The order is FEED, DRINK, PLAY, CLEAN, then the context slot (from story 9), then BOOK. BOOK stays at bottom-right, where the hold-to-picker habit lives.

**Alternatives considered:**
- `lv_imagebutton`: needs widget enabling and per-state images, with no gain.
- Plain `lv_button` per action without containers: smaller hit areas, and the flaky bottom edge is lost.

### D6. Icons: committed PNG sources → const RGB565A8 C arrays
**Sources:** small PNGs in `img/ui/`, made from the mock's SVG `<symbol>`s.

| Icon | Size |
|---|---|
| actions (`bowl`, `drop`, `ball`, `soap`, `book`) | 20 px |
| needs | 10 px |
| needs at bubble size | 16 px |
| `heart_full`, `heart_empty` | 8 px |
| particles (`p_heart`, `p_star`, `p_spark`, `p_flake`, `p_petal`, `p_leaf`) | 12 px |
| context actions (`house`, `medicine`, `moon`, `treat`) | 20 px |
| props: `cake` | about 40×42 |
| props: `pumpkin` | about 26×22 |

The mock has no book symbol, so one is drawn to match the set.

**Rasterising:**
- SVG → PNG uses a resvg CLI through `bunx` (wrapped as `bun run icons:raster`), rendered at 4× size.
- The PNGs are committed, so the rasteriser is only needed when an icon changes. Hand-drawn PNGs are equally valid input.

**Conversion:** `tools/ui_icons.py` (Pillow, already in `.venv`):
- downsizes each to its target size with LANCZOS, keeping 8-bit alpha (RGB565A8 has a real alpha plane, so there is no magenta key and no 1-bit hardening);
- emits `src/ui/icons.c` / `icons.h` as `const lv_image_dsc_t` (RGB565A8). They draw straight from flash, like the spike's flash mode, with no heap.

The C emitter should be shared with `pet-parts-rig`'s cut tool if that lands as an importable module. Otherwise `ui_icons.py` carries its own roughly 30-line emitter.

**Flash:** about 20 KB in total.

**Alternatives considered:**
- Procedural `draw::` icons: no anti-aliasing, and hearts and stars at 8–12 px look rough.
- Icons on LittleFS: `parts-all-animals` is removing the filesystem sprite path and PNGdec, so icons must not depend on it.

### D7. Head anchor contract with `pet-parts-rig`
This change consumes one query, which `pet-parts-rig` is asked to expose:

```cpp
bool petHeadAnchor(int& x, int& y, int& halfW);
```

- It returns the screen-space top-centre of the head, and the head's current half-width, for the active rig animal. Both include breathing, lean and the current age-scale tween. The half-width lets the bubble sit beside the head instead of on the face.
- It returns `false` when the active animal is not drawn by the rig.
- If the rig's final API names differ, the adapter lives in `src/ui/fx.cpp` and nothing else changes.

**Fallback for whole-sprite animals:** the existing descriptor anchor `anchors.sleepX0 / sleepY0` ("by the head", already at the head's side), with `halfW = 0`, so the `Species` struct is unchanged. When `parts-all-animals` moves every animal to the rig, the fallback goes quiet without any edit here.

### D8. Effects module (`src/ui/fx.{h,cpp}`)
**Interface:**
- `fx::burst(Particle kind, int x, int y, uint8_t n, uint8_t spread = 30)`
- `fx::say(const lv_image_dsc_t* icon, const char* text = nullptr)`
- `fx::banner(const char* text, Burst burst = Burst::None, uint16_t holdMs = 1700)`
- `fx::setAmbient(Ambient a)`
- `fx::tick(uint32_t now)`, called once per `loop()` before `lv_timer_handler()`
- `fx::clear()`, called from `applySpeciesSwap`, and wherever the pet leaves the scene (`die()` today; going away after `kind-care-rules`)

**Particles:**
- **Pool:** 8 `lv_image` objects, created at boot as children of `ui::sceneRoot()`, after the kite and ball. Because they are scene children, they draw in front of the pet, behind the screen-level HUD and buttons, and are hidden with the scene while the picker is up.
- **Slot state:** `{kind, motion, x0, y0, dx, dy, t0, delay, life, ambient}`.
- **Motions:**
  - `Rise`: an ease-out drift to `(dx, dy)`, `dy` from −40 to −90, used by bursts;
  - `Fall`: a slow sinusoidal sway downward, used by snow, petals and leaves; the flake respawns at the top after passing the horizon;
  - `Up`: a slow rise, used by February hearts;
  - `Twinkle`: in place, used by clean sparkles.
- **Fade:** `image_opa` ramps down over the last 30% of life. `image_opa` is a plain image-draw opacity, not a layered `opa`, so it allocates no layer.
- No rotation or scale: transforms cost more per pixel and were never needed for 12 px glyphs.
- **Allocation:**
  - a burst takes free slots first, then evicts ambient slots;
  - ambient uses at most 6 slots, and only free ones;
  - anything left over is skipped.
- `moveTo`-style no-op guards (as in `ui.cpp`) keep invalidation to particles that actually moved.

**Randomness:** a tiny LCG seeded from `esp_random()` at boot.

**Clean sparkles:** today's `s_sparkle[]` and `tickClean` drawing in `main.cpp` are replaced by `fx::burst(Particle::Spark, POOP_PX[i], POOP_PY[i], 1)` with the `Twinkle` motion per swept poop. `CleanAnim` keeps only its timing.

**Care-reward bursts:** one `rewardFor(action)` helper in `main.cpp`, called from `onButton` after a successful action and from the `DEBUG_KEYS` care keys (`f`/`d`/`p`/`c`, which bypass `onButton`):
- FEED, DRINK: 3–4 hearts at the mouth anchor;
- PLAY: 4 stars above the head;
- CLEAN: twinkles over each poop.

**Speech bubble:**
- **Objects:** one `lv_obj` (white, radius 12, padding 4/8, flex row: 16 px icon + `fredoka_14` label clipped to 18 characters), plus a 10×8 tail custom-draw object (`draw::fillTriangle`) as its sibling. Both are children of `sceneRoot`, created at boot.
- **Placement** each tick, only when the anchor moved, using anchor `(ax, ay)`:
  - preferred spot: beside the head on the right, as in the mock (`x = ax + halfW + 6`, top at `ay - 6`);
  - if `x + w > 318`, mirror to the left (`x = ax - halfW - 6 - w`);
  - then clamp `x` to `[2, 318 - w]` and `y` to `[28, 192 - h]` (below the 26 px bar, above the button row at 196);
  - the pet's head top sits near y 34, so "above the head" would land on the face; beside is the only placement that fits;
  - the tail is placed between the bubble edge and the anchor, pointing at it.
- **Pop-in:** an `lv_anim` on `translate_y` from +6 to 0 with `lv_anim_path_overshoot` over 200 ms. A translate on a parent moves its children without a layer.
- **Lifetime:** 2.5 s.
- **Daydream precedence:** `main.cpp` treats `fx::speaking()` as "not idle" for the daydream (`showDaydream(... && !fx::speaking())`).

**Need requests:** a small block in `main.cpp`'s loop:
- **Condition:** alive, awake (`!slp.active`), no eat, play or clean in progress, and picker closed.
- **Choice:** the lowest need below `Pet::LOW_THRESHOLD`.
- **Throttle:** at most once every 20 s.
- **Action:** `fx::say(needIcon16[i])`.

The core's `Emotion` already orders needs. This only picks an icon; it doesn't change rules.

**Banner:**
- **Object:** one `lv_obj` pill created at boot as a screen child after the action bar, so it draws above the controls:
  - bg `pinkDeep`, radius 16;
  - a 3 px bottom border in `pinkShadow`;
  - a white `fredoka_20` label;
  - `LV_SIZE_CONTENT` width, centred horizontally.
- **Animation:**
  - enter: `y` from −40 to 80 with `lv_anim_path_overshoot` over 350 ms;
  - hold for `holdMs`;
  - exit: `y` up to −40 with ease-in over 250 ms.
  - Position-only animation means no layer. The object covers about 200×36 px.
- **Queue:** a ring of 3 entries (the current one plus 2 waiting), each holding up to 48 characters plus a burst kind. A fourth request logs `[fx] banner queue full: "<text>"`.
- **Not clickable**, so taps fall through.
- **Picker:** the picker is built later on `lv_layer_top()`, so it always covers the banner. `openPicker` also pauses the banner timeline so it isn't missed.

**Why no scale or opacity pop like the mock:** in LVGL 9, `transform_scale` or `opa < 100%` on a widget with children renders it into an intermediate layer buffer, allocated at draw time. With ARGB8888 off and no PSRAM, that is a heap spike of about 200×40×3 B per frame, and an `LV_ASSERT_MALLOC` reboot risk under fragmentation. The spike only proved transforms on plain images. Translate and position animations give the same bounce with zero allocation.

### D9. Seasons, special days and birthday
**Pure resolver** in `src/core/season.{h,cpp}` (hardware-free, native-tested):

```cpp
struct DateDecor { Ambient ambient; Special special; bool greet; };
DateDecor decorFor(int month, int day, int bdayMonth, int bdayDay);
```

- Here `greet` means the day has a banner (birthday or New Year).
- `bdayMonth == 0` means no birthday is configured.
- The date tables in `specs/visual-feedback` ("Season from the date", "Special days") are encoded here.
- Precedence: birthday props > other special day. The season's ambient always applies.

`platformio.ini` `[env:native]` `build_src_filter` adds `+<core/season.cpp>`. A new `test/test_season/test_season.cpp` holds about six boundary cases: Jan 31, Feb 1, Feb 15, Oct 24, birthday on Christmas, and no birthday.

**Birthday setting:** it is owned by `kind-care-rules` as `CARE_BIRTHDAY_MONTH` / `CARE_BIRTHDAY_DAY` in `include/care_config.h`. This change includes that header with `__has_include("care_config.h")` and falls back to month 0 (no birthday). It builds, without a birthday, before `kind-care-rules` lands.

**With `first-time-setup`:** when its `src/io/settings.h` is present (`__has_include`), the birthday and name come from its read-only accessors:
- `settings::birthday(month, day)`: false or month 0 means none; it already falls back to `CARE_BIRTHDAY_MONTH/DAY` itself;
- `settings::childName()`: `""` means unset.

Without it, this change uses `CARE_BIRTHDAY_MONTH/DAY` (month 0 = none) and no name. Both lookups sit in one small `birthdayInfo(month, day, name)` helper in `src/ui/decor.cpp`, so switching is a one-place change. If `candy-redesign` lands first, `first-time-setup`'s task 6 makes the switch; otherwise it is task 7.7 here.

**Device side, `src/ui/decor.{h,cpp}`:** one full-screen custom-draw object inserted into the scene right after the trees layer (behind clouds, poop, grass and pet). It draws:
- **snow drifts:** white ellipses along `horizonY()`;
- **bunting:** pastel triangles on a sagging line at y 30–42, just under the top bar;
- **Christmas lights:** small circles on the same line, twinkling by alternating colours every 600 ms. Only that 320×14 strip is invalidated.

The **cake and pumpkin** are two `lv_image` props on the ground at fixed spots clear of the pet box, the poop slots (x 48 and 264) and the button row. The cake is at about x 6–46; the pumpkin at about x 276–302.

Because decor is part of the scene, it follows the scene's layering and swap repaint rules without any new scene-rendering requirement.

**Date wiring in `main.cpp`:**
- `updateDayNight()` already fetches `getLocalTime` every minute when `s_timeSynced`. On a `tm_yday` change, and once at boot, it calls `decor::setDate(month, day)`, which applies `decorFor(...)` and `fx::setAmbient(...)`.
- If time never synced, `decor::setDate` is never called, so nothing seasonal shows ("unknown date" requirement).
- **Greeting:** set as a pending flag on that call. It fires, as `fx::banner` plus a burst, the first loop iteration where the screen is not dimmed and the picker is closed. It then records `s_greetedYday` in RAM. A restart re-greets once, as the spec says, with no save change.

**Verification without waiting for dates:** a `DEBUG_KEYS` serial key `D` cycles a date override through the representative dates (Jan 10, Feb 5, Apr 10, Jul 4, Oct 30, Dec 24, Jan 1, and the birthday). Keys `b` (burst), `n` (banner) and `y` (say) trigger effects. This mirrors `DAYNIGHT_DEMO`.

### D10. Restyling `kind-care-rules`' controls
`kind-care-rules` adds plain placeholders:
- a labelled context button in the upper-right of the scene, which `main` relabels each frame (HOME / MEDS / BED / SNACK);
- a centred status label.

Story 9 (after that change is merged) restyles them:
- **Context button:** it becomes the action-bar slot before BOOK. Its icon is set with `actionbar::setIcon` from the same per-frame state (`house`, `medicine`, `moon`, `treat`). The placeholder button object is deleted. The core API and `main`'s state logic are unchanged.
- **Status label:** it gets `theme`'s state-message style: a cream pill, `fredoka_14` ink text, radius full, padding 4/10. It is centred horizontally in the scene and kept within y 28–192.
- **Away rule:** when the pet is away, `onButton` already returns early (per `kind-care-rules`). `rewardFor` is only called after a successful action, so no burst appears.

### D11. Dutch and English text through `ui-text`
`kind-care-rules` adds the `ui-text` capability (its design D13):
- `src/core/text.{h,cpp}`, containing `enum class Lang {NL, EN}`, `enum class TextId`, `tr(TextId)`, `setLanguage()` and `language()`;
- `ui::relabel()`, which re-applies table-backed labels;
- Dutch as the default (`UI_DEFAULT_LANG`).

This change does not modify that capability. It only appends `TextId` entries and table rows, and calls `tr()`. It never hard-codes user-visible text.

**Already in the table, restyled only:** `PickChoose`, `PickBack`, `PickMore`, `PickSwapping` (picker), `MsgSchool`, `MsgGrandma`, `MsgNapped` (state message).
- The bar's buttons and the meters become picture-only, so `BtnFeed…BtnClean`, the meter letters and `Ctx*` are no longer shown on them. Those ids stay in the table for `kind-care-rules` to keep or drop.
- `ui::relabel()` keeps covering the picker and the state label.

**New `TextId` entries added by this change:**

| TextId | NL (default) | EN |
|---|---|---|
| `BdayNamed` | Fijne verjaardag, %s! | Happy birthday, %s! |
| `Bday` | Fijne verjaardag! | Happy birthday! |
| `NewYear` | Gelukkig Nieuwjaar! | Happy New Year! |

**Fonts and the ASCII guard:**
- `kind-care-rules` keeps its table ASCII-only and enforces that with a native test, because Montserrat is ASCII-only and `LV_USE_FONT_PLACEHOLDER` is 0. Its D13 hands the relaxation to this change.
- When the Fredoka fonts land (story 1), that test is relaxed to: every table string is valid UTF-8, and every code point is in the converted range `0x20-0x7E, 0xC0-0xFF, 0x2018-0x2019`.
- The range lives in one constant shared by the `fonts` script and the test, so they cannot drift.
- `LV_USE_FONT_PLACEHOLDER` stays explicitly 0, with a comment in `lv_conf.h`. The test is the guard: a missing glyph fails `bun native` instead of showing a box to a 9-year-old.
- From then on, Dutch text may use diacritics (for example "Tot na de school, hé!").

**Calling convention:**
- Need requests are icon-only ("talking in pictures"), so they add no strings.
- `fx::banner` and `fx::say` take already-localised text, so later changes translate their own strings.
- Greetings call `tr()` at the moment they fire, so a language change applies to the next one.
- The birthday text is formatted with `snprintf` into the banner's 48-character buffer (raised from 32 to fit "Fijne verjaardag, " plus a 12-character name).

**Birthday name:** from `settings::childName()` when `first-time-setup` is present (see D9). An empty or missing name selects `Bday`.

**Banner wrap:** the banner label gets `LV_LABEL_LONG_WRAP` with a maximum width of 296 px and centred text, so long Dutch text wraps onto a second line. The pill grows to fit, about 60 px tall. This is still position-only animation and adds no layer.

### D12. Object-tree order (summary)
**Scene root:** sky → sun/moon → trees → **decor + cake/pumpkin** → clouds → birds → fireflies → butterfly → poop → grass → pet → anim foreground → ball → kite → **particles ×8** → **bubble + tail**.

**Screen:** scene root → **HUD** → **state message** → **action bar** → **banner**.

**`lv_layer_top`:** picker.

This satisfies the "Effects layering and touch" requirement: particles and the bubble are behind the controls; the banner is above them; the picker is above everything. None of the fx objects is clickable, and `LV_OBJ_FLAG_CLICKABLE` is off by default via `draw::obj`.

## Risks / Trade-offs

- **Fredoka output from `lv_font_conv` may not compile against LVGL 9 as-is.** → Task 1.2 compiles it first. The fallback is LVGL's online converter with the same settings, or Montserrat kept for one release.
- **Flash creep:** fonts plus icons add about 45 KB net, while `parts-all-animals` adds about 342 KB for six animals. → Tasks 1.2 and 1.6 record the `pio run` size before and after. Icons and fonts are uncompressed but small. If the slot gets tight, the 20 px (banner) font can drop to ASCII plus the Dutch/French accented letters only, saving about 8 KB.
- **A 36 px circle is smaller than today's 60×38 button.** → Hit containers are 64 px wide (for five actions) and run to the bottom edge, which is larger than today's targets. Verified by mashing tests on the device.
- **The bar's 80% blend over the sky costs a little per invalidation.** The sun/moon arc can pass under the bar near noon. → The strip is small and invalidated rarely. If frame time suffers, use an opaque `cream`/`navy` bar.
- **Banner movement invalidates a 320×(path) band for about 0.6 s, redrawing the sky, pet head and HUD under it.** → It is one object of about 200×36 px moving through about 10 frames, comparable to the kick ball the scene already handles. Measured in the banner story.
- **Ambient flakes cost frame time all winter.** → Capped at 6 slots of 12 px each (the mock shows 12), moved at most once per frame. If needed, flake updates can be throttled to every second frame.
- **The 26 px top bar covers anchors set for the old 14 px meters.** `dreamCy` is 42 on four animals, 54 on the groundhog and 60 on the cheetah. The 110×92 dream cloud reaches 35 px above it, so it would start at y 7–25, under the bar. `sleepY1` is 42–54. → Story 3 retunes `anchors.dreamCy` to ≥ 63 and `sleepY1` to ≥ 34 in each `src/species/*.cpp`. This is data only, verified by triggering a daydream (`z`) and sleep on every animal.
- **`touch-controls` → `Action buttons` is shared with `kind-care-rules` (its context-button and away rule are folded into this change's MODIFIED text) and possibly `play-and-games`.** → Archive this change after `kind-care-rules`. Any later change rebases its MODIFIED block on the then-current main spec.
- **The rig's head-anchor API may not exist or may differ.** → D7 isolates it behind one adapter function. The bubble ships on the descriptor fallback first (story 5) and switches to the rig anchor in story 8.
- **The birthday banner shows again after a same-day restart.** → Accepted; it avoids a save-format change. Revisit when `kind-care-rules` bumps the save version.

## Migration Plan

- **Save data:** no change; NVS is untouched.
- **Rollback:** each story is a separate commit and reverts on its own.
- **Order:** the stories in tasks.md let every intermediate build ship. The theme and fonts land first; the rig-anchored bubble lands last, after `pet-parts-rig`.

## Open Questions

- **Exact pastel and navy values for each biome:** tuned on the device by eye in story 3. Data only.
- **Dutch wording:** the Dutch strings in D11 are a first draft by Claude (Flemish-friendly). The family may want to tweak them; they are data only.
- **Low-cue rhythm:** whether the wiggle is noticeable enough, or should be a gentle colour pulse of the hearts instead. Tuned on the device.
