# Architecture — ImagiGotchi

_Updated 2026-12-04 — as-built after the swappable-animals refactor, the LVGL migration and the glow-up run (kind care rules, setup mode, the parts rig for all six animals, the candy UI, hatch-and-grow, play-and-games; merged to `main`)._

The giraffe is no longer hardcoded: it's **one data descriptor in a registry**, and animals
are switched on-device. Render and animation read the *active* descriptor, so a new animal is
data, not a code fork. The authoritative invariants are the architecture spine
(`openspec/changes/archive/2026-07-01-swappable-animals/design.md`, AD-1..15); this doc
is the as-built summary.

## 1. Layers (one-way dependencies)

```
main  →  { render, anim, rig, species, core }  →  hardware libs
              anim/pet_view → rig                      (rig → LVGL only)
```

| Layer | Files | Role |
|---|---|---|
| **core** | `pet.{h,cpp}`, `core/{sky,care,life,play,season,setup_rules,text}.{h,cpp}`, `core/{hearts,font_range}.h` | Pure logic, no hardware. `pet` (left at `src/pet.*`) = meters, emotions and the kind care rules (sick, away, weight, bedtime, grumpy). `sky` = solar/phase math. `care` = schedule + boot catch-up. `life` = stages, egg warmth, naming, gifts. `play` = touch metering, tricks, best score. `season` = decor dates. `setup_rules` = the settings POD + validation. `text` = the NL/EN table (`tr()`). All compile + unit-test under `env:native`. |
| **species** | `species/species.h`, `species/registry.{h,cpp}`, `species/<animal>.cpp` | The `Species`/`AnimSpec`/`Biome`/`FoodItem` **data types** + the registry + each animal as a data file. Hardware-free (a `struct DrawCtx` forward-decl only, for the biome tree-hook pointer). |
| **anim** | `anim/engine.{h,cpp}`, `anim/pet_view.{h,cpp}` | Species-agnostic animation engine: the emotion-base pose floor, idle rotation/tics, the foreground effect pool (eat/sleep Z's/thought bubble/bubbles/butterfly), per-species food (a const image in flash). Reads the active descriptor; shows/hides/moves pooled LVGL objects; never touches the panel. **`pet_view`** is the one seam every pet write goes through: it attaches the active species' part set to the pet rig and owns the parts arena. |
| **rig** | `rig/part_set.h`, `rig/pet_rig.{h,cpp}`, `rig/face_icon.{h,cpp}`, generated `art/<species>_{parts,props}.{c,h}` | The pet rig: every animal is drawn from separate parts (body, head, eyes, mouths, extras, appendages) as one transparent container + slot `lv_image`s created once; breathing, blink, eye-follow, mouth-on-touch, proportions. LVGL + libc only (no Arduino), so the Mac simulator (`tools/sim/`) builds the same files. The generated art is const flash data; the RAM-tier parts are copied into the **parts arena** (one 72,000 B block). `face_icon` builds the picker tile from a part set. |
| **render** | `ui.{h,cpp}`, `render/{display,draw}.{h,cpp}`, `include/lv_conf.h` | **LVGL 9.6 is the only renderer.** `ui` builds the scene object tree (biome sky/ground/stars/trees/grass layers, sun/moon, clouds, birds, critters, poop) + the meters/buttons, and holds the procedural art; sole writer of `SKY_COLOR`/`GROUND_COLOR` + the sky-phase id. `render/display` = LVGL display over TFT_eSPI (the only code that writes pixels to the panel). `render/draw` = `DrawCtx` + clip-culling primitives + `obj`/`show` helpers. |
| **ui** | `ui/*` (`theme`, `hud`, `actionbar`, `fx`, `decor`, `egg`, `namepad`, `gift`, `pethit`, `bath`, `bedtime`, `playmenu`, `gameshell`, `catchgame`, `memorygame`, `icons`, `fonts/`) | The candy chrome and the screens built on it. LVGL only (the simulator builds the same files); objects created once, no runtime allocation. See §10–§13. |
| **play** | `play/tricks.{h,cpp}`, `play/tuning.h` | Trick keyframes (seven: flip, dance, wink, bow, peekaboo, wiggle, big jump) played as a rig overlay through `pet_view`, and every play/books tuning number. Pure data. |
| **setup** | `setup/{setup_mode,portal,grownups,sky_cities}.{h,cpp}`, `setup/portal.html` | Setup mode: AP + captive portal + the bilingual page; a separate boot path. |
| **io** | `io/{save,play_save,settings}.{h,cpp}` | NVS persistence (§5): care + active species, life, play, grown-up settings. |
| **orchestration** | `main.cpp` | `setup`/`loop`, timing, LVGL touch indev, WiFi/NTP driver, the **active-species pointer + atomic swap**, backlight, the picker UI. |

## 2. The species descriptor (single source of animal truth — AD-11)

`Species` (in `species.h`) carries **everything** animal-specific, so no giraffe-ism leaks into
render/anim/main:

- `name` (internal id / `img/` folder / save key), `displayName` (picker label).
- `geom` — `w,h,x,y` + `horizonY` (buffers are sized from this; nothing assumes 150×160).
- `anchors` — mouth / food-drop / sleep-Z / thought-bubble (`dreamCx/Cy`: wishes and daydreams) positions.
- `caps` — `Capability` flags (CAP_KITE/CAP_KICK): opt-in signature moves.
- `anims` — `AnimSet` (idle rotation + variable-length tics).
- `biome` — `Biome` (8-phase palette table + grass/stars/trees/fireflies + a tree draw-hook).
- `food` — its own `FoodItem` (a const image compiled in by the cut tool + size); `img == nullptr` draws nothing.
- `snack` — its own treat (`FoodItem`, 32 px), never the meal: SNACK drops it, FEED drops `food`.
- `ball`, `dreams`/`dreamN` — the kick ball and daydream pictures (64×64; never a wish look-alike: no food, drink, ball, soap or medicine), const images from `src/art/<species>_props.h`.
- `parts` — the generated `PartSet` the rig draws (required). The picker tile is its head, so there is no icon field.

The registry (`registry.cpp`) holds the `SPECIES[]` list; `main` is the only module that swaps
(`setActiveSpecies`), everyone else reads `activeSpecies()`.

## 3. Runtime shape (single-threaded `loop()`, ~5 ms `delay` + LVGL)

```
loop():
  powerDarkPoint()            (power-saving: enter dark / light-sleep until a wake / leave dark; before `now`)
  apply latched species swap  (top of loop only — AD-13; lv_refr_now first so "swapping..." shows)
  pet.update(dt)              (world-clock rules; skipped while an egg screen or a game is up)
  updateDayNight() [1/min]    (recompute sun pos + phase; setSkyPhase indexes the ACTIVE biome)
  BOOK hold -> picker         (grace-tolerant tracker; the tap/press events come from LVGL buttons)
  picker modal (if open): lv_timer_handler() + return (scene hidden, frozen)
  ui::animateScenery()        (move pooled movers / sway grass; LVGL redraws only what changed)
  anim engine: resolve the one pet writer this frame (kick > tic > emotion — AD-5)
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
│   ├─ pet rig        container + slot lv_images (the active species' parts)
│   ├─ foreground pool  food / snack image, glass (ui/drink), sleep Z's, thought cloud+image (wish or daydream), play butterfly, bubbles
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
- **The thought bubble** (books-tricks-wishes D8): one 110×92 custom-draw cloud + one `lv_image`.
  `anim::showThought(show, img)` takes any const image and centres it on the cloud from the image's
  own size (40 px wishes and food, 64 px daydreams), no scaling; the pet glances at it. `main.cpp`'s
  `bubbleTick` picks the picture: a wish (`Pet::wish()`, below 40: the species' food or the 40 px
  `icon_wish_glass/ball/soap/medicine`; 3.8 s on, 12 s gap) else, while Happy, the next daydream
  (`Species::dreams`, 20 s gap). It pauses (and hides at once) for an egg, sleep, away, eating, play,
  clean, a trick, Reading, a party, any `Mode` but Normal or the picker / keypad, and hides when the
  wish changes. The worn gift is built before the pool, so it draws behind the cloud.
- **Art** is const **RGB565A8** `lv_image_dsc_t`s in flash (colour plane then alpha plane, 3 B/px),
  generated by `tools/cut_parts.py`; nothing is decoded at runtime. The only RAM image is the 80×80
  kick ball (it rotates every frame): `reloadBall()` copies the active animal's ball into it, then
  `lv_image_cache_drop` + re-sets the src.
- **Display**: one 320×24 partial draw buffer (15 KB), blocking SPI flush via TFT_eSPI
  (`setSwapBytes(true)`: LVGL renders little-endian RGB565 and the generated art is LVGL-native; any other
  combination gives scrambled colours), millis() tick, `LV_DEF_REFR_PERIOD` 33 ms.
- **Touch**: an LVGL pointer indev over the XPT2046 — raw pressed/released (no debounce, so
  taps and rubs see exact press edges), read timer 10 ms, wake-on-tap inside the read
  callback so the tap still reaches the widget. Care actions fire on `LV_EVENT_PRESSED`. BOOK's 800 ms
  hold-to-open-picker is a tracker in `loop()` with a 160 ms dropout grace (resistive touch drops out
  mid-hold), not `LV_EVENT_LONG_PRESSED`.
- **Boot order**: GPIO21 (backlight) driven low and the RGB LED off as the first statements, the parts
  arena allocated first (largest block), then WiFi/NTP (`syncTime`, driver needs the heap; a lit boot waits
  at most 8 s for Wi-Fi + 4 s for NTP, a quiet boot 10 + 8), then LVGL init + object tree, then the first
  frame (`lv_refr_now`) and only then the backlight. There is no `TFT_BACKLIGHT_ON`: TFT_eSPI never touches
  GPIO21.
- **Power (power-saving)**: `core/power` (`power::Idle`, pure) decides Awake → Dozing → Dimmed → Dark;
  `main` applies it. Doze = no look (the pet keeps its real mood; the sleeping look is real sleep only); Dim = backlight 28 + LVGL refresh 200 ms + loop delay
  20 ms; Dark is applied at one point, `powerDarkPoint()` at the top of `loop()`:
  - **light sleep only** (`esp_light_sleep_start`, never deep sleep): RAM, LVGL, the rig and the arena stay;
  - **enter**: save, `Serial.flush`, backlight 0 (LEDC duty 0 — no PWM duty during sleep), panel sleep through
    `render/display` only (`display::sleep`: waits for a flush, DISPOFF + SLPIN);
  - **wake sources**: GPIO36 (PENIRQ) and GPIO0 (BOOT), armed with the touch ISR disabled first
    (`gpio_intr_disable`), restored after (NEGEDGE + `gpio_intr_enable`); the touch is confirmed with
    `ts.isrWake = true; ts.touched()` (the waking edge is lost), BOOT with `digitalRead(0)`; a rejected sleep
    (a pin already low) is a GPIO wake; unconfirmed wakes are silent (dark again, counted);
  - **after any wake** one loop pass runs with the panel asleep and nothing rendered, so the normal care tick
    charges the gap first; a lit wake then **refreshes before the backlight** (`lv_refr_now`, DISPON, backlight);
  - **the waking tap is swallowed**: `touchRead` reports RELEASED until a ≥ 100 ms raw release (only wakes from
    Dark; Dozing/Dimmed taps act);
  - **care across dark (D7)**: the timer wakes the device 1 s after the earliest world-clock change
    (`care::nextEdgeUtc`: bedtime, wake time, school start/end; or main's offline nap / stage nap start and
    end), so the flags never change inside a sleep. The wake pass charges the gap (`chargeCare`, ≤ 60 s steps
    of the normal `Pet::update`; no catch-up cap or floor), **then** refreshes the flags (`refreshCareFlags`,
    throttle bypassed). A flag flip there is the edge: wake time, bedtime (untucked) and school end light the
    screen (`lightForEdge`: `litWake` + SLPOUT, relit at the next loop top); everything else saves when dirty
    and sleeps again. Dark minutes count as powered-on life minutes; a baby's nap counter runs in the dark;
  - **loop order is load-bearing**: `chargeCare(now)` runs before `refreshCareFlags()`, so a gap is charged under
    the flags that held for all of it. Never move a flag refresh above the care tick. Before the first dark sleep
    main charges and refreshes too (an edge in the throttle's last minute must not be slept across). Which edge woke
    the board is read from the flag flip after the wake, never from the armed timer (the light-sleep clock runs fast,
    and a 0 timer would mean "no timer");
  - **the backlight is lit in one place per path**: a lit boot at the end of `setup()` after the first frame, setup
    mode after its first frame, a dark wake in `leaveDark` after a fresh frame. At night only a tap or BOOT lights
    it; the schedule's own lit wakes are the wake time, bedtime (untucked) and school end;
  - **dark boots** (`s_darkBoot`) draw no frame and never write a backlight above 0: `setup()` ends in `enterDark()`
    with `power::Idle::startDark`. They are the nightly time check and the clock retry (the `RTC_NOINIT` record
    `s_powerRec`, trusted only after `ESP_RST_SW`), and an unexpected reset (panic / WDT / brownout) inside the
    night window by the kept clock. Power-on (also an EN reset) and settings restarts light. Any boot inside the
    night puts the pet to sleep at once (`Pet::sleepNow`: no fresh wake window, no need change);
  - **nightly time check**: at `TIME_CHECK_MIN` (03:00, inside the night window), dark with a known clock,
    `powerDarkPoint` saves, writes the record and `esp_restart()`s instead of sleeping; the quiet boot re-syncs NTP
    and logs `[power] clock drift ±N s over H h`. A lit screen postpones it to the next dark moment before the wake
    time, else that night is skipped. One function decides (`care::timeCheckUtc`, latched per night by the record's
    `lastCheckUtc`, so a clock NTP stepped back never repeats it); the dark timer only arms a future check.
    `time()` survives a software or panic reset; if NTP fails, a kept clock this chip once synced counts as known.
    `syncTime` waits for a real SNTP answer (`sntp_get_sync_status`), since `getLocalTime` returns at once on a
    kept clock. The **clock retry** (no NTP, a network stored) is the same quiet restart on `care::clockRetryDelayMs`
    (count in the record; only while Dark and in Normal mode);
  - **developer**: `-DPOWER_NO_SLEEP` caps the chain at Dimmed (see the development guide's "Debug builds" for it
    and the other test flags). Every backlight write logs `[power] backlight N`.

## 4. Live species swap (AD-13)

A swap request is **latched** and applied at exactly one point — the top of `loop()`, before
`pet.update()` — as an atomic sequence, so no frame straddles two species:

1. cancel all in-flight animations + reset pose state,
2. `save::captureActive` (animal A's stats), switch species, re-place the pet image at the new
   geometry (the parts arena is a fixed 72,000 B block allocated **once** in `setup`, never
   reallocated — this avoids a heap peak that would otherwise fail/fragment),
3. `save::loadActive` (animal B's own stats), attach B's part set to the rig (copy its RAM tier
   into the arena) + copy B's ball + reset anim indices,
4. restyle from B's biome (`setSkyPhase`, `ui::onSpeciesChanged`) + invalidate the scene (the layers
   read the active biome on each draw, so no objects are created/freed), then persist.

Triggered by the on-device picker (long-press BOOK → grid → tap). A dev serial trigger exists
behind `-DDEBUG_KEYS` only.

## 5. Persistence (AD-8)

NVS namespace `"giraffe"` holds three independently versioned blobs, one feature each (they never
read or write each other); grown-up settings live in a fourth place:

| Key | Module | Content |
|---|---|---|
| `"pet"` | `io/save` | `SAVE_MAGIC = 0x6A`, v2, 104 B: active species id, last-seen UTC, one care block per registry slot (needs, poop, weight, sick/away/tucked flags, timers). A v1 (`0x69`) save is migrated once (its old `dead` flag becomes `away`). |
| `"life"` | `io/save` | `LIFE_MAGIC = 0x4C`, v1: one record per slot (kind Unstarted/Egg/Hatched, stage, celebrated, egg warmth, name, style counters, gifts; 40 B each). |
| `"play"` | `io/play_save` | `PLAY_MAGIC = 0x50`, v2 (36 B): per slot play points, learned-trick bitmask (seven bits), best catch count, counted books. A v1 record (28 B, no books) migrates once on load (`[play] v1 -> v2`, books 0); anything else starts fresh. |
| namespace `"setup"`, key `"cfg"` | `io/settings` | `MAGIC = 0x53`, v1: Wi-Fi, child name, birthday, language, sky city, time zone, school schedule and breaks. Read once at boot; written only by setup mode and the dev seed. |

On boot the active id is validated against the registry (unknown → default species, no boot-loop);
each animal's block is independent. Restore is as-is: the boot catch-up (`runCatchUp`, §12) applies
the elapsed time afterwards. Care and play writes are throttled to once per 5 s (plus immediate writes
on swap and game end); a heartbeat keeps last-seen at most 5 min stale. Registry slots are
append-only (the blobs index by slot). A factory reset erases the whole NVS.

## 6. Key invariants (keep true)

1. **core stays hardware-free** — `pet` and `core/*` and `rig/expression` compile under `env:native`; `bun native` is the safety net.
2. **No species-specific literal outside the descriptor** (paths, geometry, anchors, palette, props).
3. **Art is compiled in as const LVGL images** (RGB565A8, in flash) by `tools/cut_parts.py`: no filesystem, no PNG decode, no transparency key. Never hand-edit `src/art/*`; fix the cut config or the art and re-cut.
4. **No direct panel draws** — only the LVGL flush in `render/display.cpp` writes pixels (and only `display::sleep`/`wake`/`on` send panel sleep commands). Objects are created once at boot (the picker, built on open, is the one exception) and only shown/hidden/moved.
5. **One pet writer per frame** by priority `kick > tic > emotion` (AD-5), always through `pet_view`. Every species has a part set (`Species::parts` is non-null); away = `pet_view::setVisible(false)`. The rig's RAM tier lives in the parts arena, which only a species swap rewrites (the picker no longer borrows it). Foreground effects are separate LVGL objects in front of the pet and never touch its parts.
6. **Custom draw callbacks cull every primitive against the clip area** (`draw::` helpers do); after rewriting a RAM image buffer (the kick ball) `lv_image_cache_drop` + re-set src.
7. **Heap is tight (no PSRAM)** — no per-frame/per-animation big mallocs; an LVGL assert logs `[lv-assert]` and restarts. The parts arena is allocated first at boot; WiFi/NTP runs before LVGL init (the driver needs ~55 KB; started after LVGL's object tree it failed to init its rx buffers).
8. **Display on HSPI, touch on VSPI** — separate buses; upright only.
9. **Every animal defines its own food, snack + biome** (project rule — no drawn-apple fallback, no borrowed world). A missing food image (`img == nullptr`) draws nothing, so a descriptor can ship before its food art.
10. **The picker tile is the animal's face**, drawn from its part set (`rig/face_icon`, scaled, straight from flash). Built on `lv_layer_top()` on open, deleted on close; scene hidden; LVGL flex 4-column row-wrap grid, "more" paginates.
11. **Every invalidated area costs a full scene pass**, whatever its size (measured: six tiny sleep-Z areas a frame cost ~20 ms). Several small movers changing every frame are expensive: group them in one object and invalidate only on whole-pixel changes (the sleep Z's: one box, 10 fps steps, 48 → 26 ms frames).
12. **No opacity / transform / scale styles on the rig container, a parent of it, or any widget with children** (no PSRAM: LVGL would malloc a full-area draw layer). Scale only per `lv_image`; move in whole pixels at scale 256. Effects allocate nothing at runtime and take their motion from the loop clock (no `lv_anim`).
13. **One versioned NVS blob per feature** (§5); neither touches another. Life records migrate forward, never reset; registry slots are append-only. A pet's stage only ever rises (`life::refresh`), so a wrong clock can't shrink it.
14. **Species swap is latched** and applied only at the top of `loop()` (§4); the arena is never reallocated.

## 7. Hardware (pinout)

| Function | Pin(s) | Bus |
|---|---|---|
| Display (ILI9341) | MISO 12, MOSI 13, SCLK 14, CS 15, DC 2, RST -1, BL 21 | HSPI |
| Touch (XPT2046) | IRQ 36, MOSI 32, MISO 39, CLK 25, CS 33 | VSPI |
| Backlight PWM | GPIO 21 via `ledc` ch 0, 5 kHz, 8-bit; driven low first in `setup()`, duty 0 while dark | — |
| Wake sources (light sleep) | GPIO 36 (touch PENIRQ), GPIO 0 (BOOT), both low-level | — |
| RGB LED (unused) | GPIO 4/16/17, active low: driven high (off) at boot | — |
| Speaker (unused) | GPIO 26 | — |

Touch is calibrated with raw bounds `TS_MINX/MAXX/MINY/MAXY`; the display is upright (`setRotation(1)`, 320×240) — there is no flipped build.

## 8. Art pipeline (AD-14)

`img/<species>/*.png` (clean, transparent poses; `tools/clean_art.py` preps them) is cut by
`tools/cut_parts.py` per `tools/parts/<species>.toml` into const LVGL images and a part table in
`src/art/<species>_parts.{c,h}`, plus the props (food, snack, kick ball, daydream objects) in
`src/art/<species>_props.{c,h}`. All of it is compiled into the app partition (`max_app_4MB.csv`, no
filesystem); the cut tool prints the flash total against the app budget. See the
[development guide](./development-guide.md#cut-parts-rig-species),
[part-friendly-art.md](./part-friendly-art.md) and the README's "Adding an animal".

## 9. Pet rig (pet-parts-rig)

Every animal's descriptor has a part set (`Species::parts`, a generated
`art/<species>_parts.{c,h}` `PartSet`) and is drawn by `rig/pet_rig` from separate parts, through
the `pet_view` seam. The panda is the reference cut (`tools/parts/panda.toml`); the others differ
in anatomy only (see the development guide's cut-config notes).

**Roles and slots.** A part has a stable `PartRole` id (`rig/part_role.h`; appended, never
renumbered), a rectangle in rig space (the grown-up canvas), an `attach` (moves and scales with
the HEAD or the BODY) and a tier (`ram`). The panda's cut (`tools/parts/panda.toml`) has these
roles:

| Group | Roles |
|---|---|
| base (required) | `body`, `head`, `pupil_l`, `pupil_r`, `closed_l`, `closed_r`, `mouth_smile`, `mouth_open` |
| drawn-in eyes | `eyes_star_l/r`, `eyes_sad_l/r`, `eyes_hungry_l/r`, `eyes_tired_l/r`, `eyes_bored_l/r`, `eyes_read_l/r` |
| mouths | `mouth_grin`, `mouth_frown`, `mouth_wavy`, `mouth_o`, `mouth_tongue`, `mouth_flat` |
| extras | `sweat`, `sick_face`, `dirt_face`, `dirt_body`, `fly`, `book`, `sleep_gear`, `tail` |
| kick bodies | `body_kick1`, `body_kick2` |
| reserved | `ear_l`, `ear_r` (not cut for the panda: its ears are part of the head) |

The rig owns one transparent full-screen container and 15 slot `lv_image`s, created once, back
to front: tail, body, dirt_body, book, ear L/R, head, sick_face, dirt_face, eye L/R, mouth,
sweat, sleep_gear, fly. An expression or animation only re-points a slot at another role's
descriptor (`lv_image_set_src`), moves it whole pixels, or scales it (proportions, the half-blink
squash). Nothing ever sets opacity or a transform on the container (no layer buffers without
PSRAM). A per-slot cache of the last position and scale means an unchanged frame invalidates
nothing.

**Expressions** (`rig/expression.cpp`, pure, native-tested): `expressionFor(emotion, roles)`
gives eyes, mouth, extras and motion (breathing speed, blink, head drop, follow, hop, fly buzz).
A missing special eye set falls back to the pupils, a missing mouth to the smile, a missing
extra to nothing. Its switch is exhaustive with no `default:` and builds under `-Werror=switch`, so a
new `Emotion` fails `bun native` until it gets a row.

| Emotion | Eyes | Mouth | Extras |
|---|---|---|---|
| Happy | pupils | smile (idle: grin) | — |
| Excited | star | open | — (a hop on entry) |
| Hungry | hungry | o | — |
| Thirsty | tired | tongue | sweat |
| Bored | bored | flat | — (head 1 px lower) |
| Sad | sad | frown | — (head 2 px lower) |
| Sick | pupils (slow) | wavy | sick_face |
| Dirty | pupils | smile | dirt_face, dirt_body, fly (buzzing) |
| Sleepy | closed (under the mask) | smile | sleep_gear (slow breath, no blink/follow/mouth) |
| Reading | read | smile | book (no follow) |
| Grumpy | bored | frown | — |

**Animations** (`pet_view` → rig):

| Writer / animation | Rig behaviour |
|---|---|
| idle rotation `happy` / `happy2` / `happy3` | neutral / a 2 px lean + glance to alternating sides / the grin |
| tic `blink` | `blinkNow()` (the rig also blinks by itself, sometimes twice) |
| tic `ears_up` / `ears_down` | ears ±2 px if the set has ears, else a 2 px head hop up and back |
| tic `tail_left` | the tail part shows for the tic |
| kick `showSpecial(Kick1/Kick2)` | the body slot shows `body_kick1/2` on the kick timing; the head stays rig-driven |
| eat / drink | the pupils watch the item drop; the mouth closes, opens as it arrives, then opens and closes once per bite |
| play: butterfly / bubbles / kick | the pupils watch the butterfly / the newest bubble (mouth open) / the ball |
| clean | the pupils watch the first sparkle |
| thought bubble (wish / daydream) | a glance at the bubble |
| sleep | the Sleepy expression; the Z's rise from beside the head, clear of the sleep gear |

Animation cues are per frame (`pet_view::lookAt(x, y, prio)`, `pet_view::mouthCue`), set by
`anim::show*` / `main.cpp` and cleared after each `pet_view::tick()`. A finger always wins over a
look target. While an animation watches its prop, the open pupils show even over drawn-in eyes
(eating and playing happen while Excited, whose star eyes cannot follow anything).

**The arena.** The rig owns one 72,000 B block: `attach()` copies the RAM-tier parts (base parts plus the promoted star eyes and
grin, 65,556 B for the panda) into it, largest first, 4-byte aligned, ~9.5 ms. Everything else
draws straight from the const flash arrays. Only a swap touches the arena: it detaches and
re-attaches. The picker draws its faces from flash and leaves the arena alone.
If the RAM tier does not fit, the rig logs `[rig] arena too small` and draws everything from
flash (slower, still correct).

**Anchors.** `pet_view::anchors()` returns the live mouth (the smile's centre on the head) and
derives the food drop, sleep-Z path and thought bubble from the live head top and half-width,
so they track breathing, lean and proportions; the descriptor's fixed anchors are the fallback
while the rig is not placed. `petHeadAnchor(x, y, halfW)` (in `anim/pet_view.h`) is the public head
anchor; it returns false while the pet is hidden.

**Proportions.** `setProportions({body, head, eye}, tweenMs)` tweens with smoothstep, feet
planted; at exactly 1.0 every part is a plain blit again. `life::stageProfile` supplies the
proportions per life stage (§11); the `--baby` sim flag and a debug toggle use the baby preset.

Debug (`-DDEBUG_KEYS`): a `[rig]` line every 3 s (whole-refresh ms, the pet's own draw ms, heap),
`[rig] head anchor` once a second (10×/s while tweening), `[rig] idle <pose>`; keys `e` (emotion
override), `a` (away), `w` (a 10 s synthetic finger sweep); the full key list is in the development guide's
"Debug builds". Measurements:
`openspec/changes/archive/2026-12-04-pet-parts-rig/measurements.md`.

## 10. Candy chrome (candy-redesign)

The controls have one shared look, owned by `src/ui/theme.{h,cpp}`: the palette tokens,
the shared `lv_style_t`s and the three Fredoka bitmap fonts (12/14/20 px, `src/ui/fonts/`,
regenerated by `bun run fonts` from `assets/fonts/Fredoka-SemiBold.ttf`; the glyph range lives
once in `src/core/font_range.h`, and `test_text` checks every `tr()` string against it).
`theme::init()` runs in `setup()` before any control; `theme::setNight()` is driven from
`setSkyPhase()` so the chrome flips with the sky. Nothing else hard-codes control colours.

Icons are const RGB565A8 arrays in flash (`src/ui/icons.{c,h}`, generated by `bun run icons`
from `img/ui/*.png`; `bun run icons:draw` redraws the sources), so no filesystem is needed.

The bottom row is `src/ui/actionbar.{h,cpp}`: round 36 px buttons built from a list, each inside
a transparent hit container that tiles y 196-240.

### Adding an action
1. Draw/add the icon: a PNG in `img/ui/` at 4x the target size (20 px icon = 80 px PNG), a row in
   `ICONS` in `tools/ui_icons.py`, then `bun run icons`.
2. Add one `ActionDef {id, &icon_xxx, theme::COLOR}` to `ACTIONS[]` in `src/main.cpp` (max six; the
   bar spreads them evenly) and a `case` for its id in `onButton`.
3. Look-check without the board: `bun run sim -- --shot x.png --species panda` draws the real bar
   (`--pointer X,Y --press` taps it, `--latch ID` shows the ring, `--night` flips the theme); keep
   `SIM_ACTIONS` in `tools/sim/app.cpp` in step with `ACTIONS[]`.

### Top bar, effects and the exported effect API (groups 3-6)

All three modules are LVGL-only (the simulator builds them), created once at boot, and never
allocate at runtime: motion is computed from the loop's clock in `tick(now)` (no `lv_anim`, no
layers: particles use plain image opacity, the bubble and banner use translate/position only).

- **`src/ui/hud.{h,cpp}`** - the 26 px top bar (`hud::build(screen)`, after the scene).
  `hud::setName(const char*)`, `hud::setAge(const char*)`, `hud::setBadge(const char*)` (null or
  empty hides age/badge; the name shrinks first, the four heart meters never move),
  `hud::setNeeds(const uint8_t v[4], uint8_t lowThreshold)` (hunger, thirst, fun, hygiene;
  hearts = `heartsFor(v)` from `core/hearts.h`; a low need hops, never turns red) and
  `hud::tick(now)` for the hop.
- **`src/ui/fx.{h,cpp}`** - `fx::build(sceneRoot)` (8 particle images + the bubble, after the
  kite) and `fx::buildBanner(screen)` (after the action bar). Then:
  `fx::burst(Particle, x, y, n, spread = 30, Motion = Auto)` (Heart/Star rise, Spark twinkles,
  Flake/Petal/Leaf fall; a burst takes free slots, then evicts ambient ones),
  `fx::say(icon16, text = nullptr)` + `fx::speaking()` (2.5 s picture bubble beside the head),
  `fx::banner(text, Burst = None, holdMs = 1700)` (queue of 3, texts to 48 bytes, wraps to two
  lines, 4th request logged and dropped), `fx::tick(now)` (once per loop, before
  `lv_timer_handler()`), `fx::pause(on, now)` (the picker), `fx::clear()` (species swap, the pet
  leaving), `fx::seed()`, `fx::setHeadAnchor(fn)`.
- The bubble's head anchor is injected: `main.cpp` installs `headForFx` (the rig's
  `petHeadAnchor`, else the descriptor's `sleepX0/sleepY0` with halfW 0); the simulator installs
  the rig's own.
- **`src/ui/decor.{h,cpp}`** (seasons, special days, birthday; the date logic is the pure
  `core/season.{h,cpp}`: `season::decorFor(month, day, bdayMonth, bdayDay)` -> ambient, special, greet).
  `decor::build(sceneRoot)` runs inside `ui::buildScene` right after the trees (behind clouds, poop,
  grass and the pet) and makes one full-screen custom-draw layer (snow drifts, bunting, Christmas
  lights; only the lights strip is invalidated, every 600 ms) plus the cake and pumpkin `lv_image`s.
  `decor::setDate(month, day)` applies the decor + `fx::setAmbient(on, kind, motion)` (snow, petals and
  leaves fall, February hearts rise: at most 6 live ambient particles, free slots only, a burst evicts
  them) and arms that day's greeting. `decor::tick(now, canGreet)` fires it once per date (RAM only: a
  restart re-greets) as `fx::banner` + burst: `BdayNamed`/`Bday` (hearts + two stars) or `NewYear`
  (stars). `main.cpp` calls `setDate` only when the clock is synced (so an offline boot shows no
  seasons) and again when the date changes. The birthday and the child's name come from
  `decor::birthdayInfo` = `settings::birthday()` / `settings::childName()` on the board
  (`setup_rules::birthday`: the stored date, else `CARE_BIRTHDAY_*`, which is 0 = none by default;
  no stored birthday means no birthday, never a 1 Jan placeholder); `decor::setBirthday` overrides it (simulator, tests).
- **`actionbar::setIcon(id, icon)` / `actionbar::setLatched(id, on)`** and the `ACTIONS[]` list
  are described above.
- Care rewards live in `main.cpp` `rewardFor(Reward)` (FEED/DRINK hearts at the mouth, PLAY stars
  over the head, CLEAN twinkles per swept poop once a bath completes); the DEBUG_KEYS care keys call it too. CLEAN no longer
  cleans at once: it enters `Mode::Bath` (`ui/bath.*`: sponge, bar, bubbles; `bath::tick` returns Complete, which calls `pet.clean()`).
  Touches on the pet come from the `ui/pethit.*` hit object through `onPetEdge` (rub = cuddle beats, tap = hop).
  Debug key `c` toggles the bath (it used to clean at once). Debug keys
  (build with `-DDEBUG_KEYS`): `q` burst, `y` bubble, `n` four banners at once ('b' stays tuck-in),
  `J` cycles a date override (10 Jan, 5 Feb, 10 Apr, 4 Jul, 30 Oct, 24 Dec, 1 Jan, the birthday, off;
  the spec's `D` was already "force day"; needs a synced clock).
- Sim: `--bath PCT[,X,Y]` (the sponge bath) and `--burst-at X,Y` (the particles at the finger), `--needs H,T,F,C`, `--name/--age/--badge`, `--burst heart|star|spark`, `--say [TEXT]`,
  `--banner TEXT` (repeat to queue), `--date M-D` (the date; shoots winter, February, spring, autumn, Halloween, Christmas, 1 Jan), `--birthday M-D --child NAME` (set before the date), `--lang nl|en`; interactively `b y c h`. Shots run on a 33 ms/frame fake clock.

## 11. Life stages (hatch-and-grow)

- **Core:** `src/core/life.{h,cpp}` is hardware-free and native-tested (`test/test_life`): stage from
  real calendar days (baby 1-2, kid 3-4, teen 5-6, grown 7+), egg warmth, the mash-capped style
  counters and `decideStyle`, `needRateQ8` (baby x1.5, kid x1.25), `napPolicy`, `schoolExempt`, and
  `stageProfile` (rig proportions per stage). `main` passes plain inputs (UTC epoch, tz offset, ms).
- **Save:** NVS key `"life"` (same namespace as `"pet"`), `LifeSaveV1 { magic 0x4C, ver 1, pad, LifeRec[8] }`
  by registry slot (324 B), own dirty flag written by `save::tick`. Care (`"pet"`, v2) and life never read
  or write each other. A future `"life"` version migrates its records forward; unknown data = fresh
  records (panda `Egg` and made active, others `Unstarted`).
- **Boot order:** `syncTime` -> `save::restore` (care) -> `save::restoreLife` -> `lifeRefreshAll`
  (clock adopt + stage recompute for every hatched slot; a raised stage leaves a party pending) ->
  UI -> `updateDayNight` -> `runCatchUp`. `awakeMin` (no-clock fallback) ticks once a minute.
- Serial: `[life]` lines (`fresh`, `load v1`, per-slot dump, `stage ...`).
- **The party gate:** `stage > celebrated` alone never plays it; it waits for home + awake + a touch on the plain
  home screen (`s_mode == Normal`; the naming keypad likewise waits for Normal and no party). Until it plays the rig
  stays at the `celebrated` stage's size and the gift is not worn; needs already follow the real `stage`. The commit
  (`celebrated`, gift bits for every skipped stage, save) happens at the gift pop, so a power cut mid-party replays it.
  The worn gift is the highest `gifts` bit (`life::wornGift`), drawn procedurally by `ui/gift.cpp` at `petHeadAnchor`.
- **Egg and hatching (group 2):** `Species::egg` is an `EggLook` (RGB565 base + mark colour + `EggPattern`; the
  six looks live in `src/species/egg_looks.h`). `src/ui/egg.{h,cpp}` is one culled custom-draw object (shell,
  shadow, pattern, shine, cracks) plus the hint label under a full-screen transparent overlay that owns the press;
  built once, hidden until needed, wobble from the loop clock (no `lv_anim`). `main.cpp`: `syncEggScreen` makes
  the screen match the active record (`Unstarted` -> `Egg`, egg screen, or the pet at its stage's proportions),
  `eggTick` runs `life::eggStep` every 250 ms (cracks at 33/66/90, progress saved on each crack and every 5
  points), `hatchNow` bursts, shows the baby at `stageProfile(Baby)` instantly and sets the needs full. While the
  egg screen is up `pet.update` and the boot catch-up are skipped, the action bar / context button / top bar are
  hidden (`actionbar::setVisible`, `hud::setVisible`), BOOK-hold and the picker are off, and school never applies
  (`life::schoolExempt`). `pet_view::setProportions` applies `life::stageProfile(celebrated)` at boot, on swap
  and at hatch. Sim: `bun run sim -- --shot X.png --species duck --egg 70`.
- **Naming and the picker (group 3):** the name rules (letters only: A-Z, a-z and e-acute e-grave e-circumflex
  e-diaeresis a-grave c-cedilla i-diaeresis o-diaeresis u-diaeresis; at most 8 *letters*, never bytes; stored
  "first upper, rest lower") are pure in `core/life` (`nameAppend`, `nameFrom`, `nameBackspace`, `setName`).
  `src/ui/namepad.{h,cpp}` is the keypad: an LVGL buttonmatrix (Belgian AZERTY + an accent pad) and three buttons
  on `lv_layer_top()`, built on open and deleted on close. `lv_keyboard` / `lv_textarea` stay disabled. `main.cpp`
  `scheduleNaming` arms it 2.3 s after hatching, at boot and after a swap for a hatched-but-unnamed animal; while
  it is up `loop()` takes the picker's early return, BOOK-hold is off and the party gate needs a name.
  `refreshHudName()` feeds the top-bar name slot. Picker tiles show `LifeRec::name` (else `displayName`);
  unhatched animals draw `egg::drawIcon` in their `EggLook`; a species without a parts rig is a dimmed egg that
  ignores taps. Sim: `--namepad [TEXT] [--accents]`, `--picker-names`.

## 12. Care rules and setup mode (kind-care-rules, first-time-setup)

- **Rules live in `Pet`** (core, native-tested); `main` only feeds wall-clock facts (UTC, local time,
  school/night flags). The pet never dies: after 2 world-hours at Hunger/Hygiene 0 it is sick, after 24 sick
  hours it goes to grandma's (`away`, world paused, rig hidden through `pet_view::setVisible(false)`),
  and HOME returns it with every need at 50 or more. Needs, poop and sick timers run on world time:
  paused at night and at grandma's, 1/4 speed at school. `care::Schedule` (bedtime, wake, school days and
  hours, holiday ranges) comes from `core/care` defaults overridden by `settings`.
- **Context button:** HOME (away/school) > MEDS (sick) > BED (night, untucked) > SNACK. BED opens bedtime
  (`ui/bedtime`), which tucks the pet in and dims the screen; an untucked night makes the morning Grumpy.
- **Boot catch-up** (`care::catchUpWorldMs` + `Pet::catchUp`, only with a synced clock): night 0, school 1/4, capped at 4 world-hours, never below 25.
  Without NTP there is no school, night or catch-up, and the pet naps after 2 h untouched.
- **Setup mode** (`setup/setup_mode`): the boot gate in `setup()` sends a board without complete settings, or
  with a settings request (`Intent`), into a path that never builds the pet scene: AP + captive portal,
  the gzipped bilingual page (`portal.html`), a Wi-Fi check, a "Later" option; it always leaves by restart.
  Settings come back via the picker's gear (3 s hold) or BOOT (3 s). Factory reset = `settings::factoryReset()`
  (`nvs_flash_erase()` + restart), from BOOT held 10 s or the page's reset form. `[env:gift]` injects no
  credentials; the developer `.env` only seeds `SEED_*` values.

## 13. Play (play-and-games)

- **One pet hit object** (`ui/pethit`) classifies every touch on the pet through `core/play`'s
  `TravelMeter`: a rub is cuddle beats (hearts, +Fun), a short tap is a hop, and in bath mode a rub fills the
  bath bar.
- **One interaction mode at a time** (`s_mode` in `main.cpp`: Normal, Bath, Bedtime, Menu, Catch, Memory; `setMode`
  exits the old before entering the new). Games freeze the care clock in orchestration (`loop()` skips decay;
  the tick resets on exit), not in `Pet`.
- **PLAY opens `ui/playmenu`** (Catch, Memory, Quick play). `ui/gameshell` is the shared game frame; `ui/catchgame`
  and `ui/memorygame` are the games. Quick play is the old PLAY rotation (butterfly, bubbles, kite, kick).
- **Play points, books and tricks:** points, counted books, learned tricks and the best catch live in the `"play"`
  blob (`io/play_save` v2, per species slot) and never touch the care blob. No currency: points and books only teach
  tricks. Points teach flip (3) and dance (7); counted books teach wink, bow, peekaboo, wiggle and the big jump (2, 4,
  7, 10, 14; `core/play` `tricksForBooks`). A BOOK tap records one pending read (eligibility sampled before
  `pet.read()` and the nap wake: hatched, home, visible, awake, not already reading); `loop()` judges it when Pet's
  Reading ends (same animal, home, picker closed, visible; `play::bookCounts` with a 20 min per-slot gap kept in RAM,
  so the first book after boot counts). A swap or opening the picker drops it. A counted book sparks at the head and
  announces a newly taught trick (performed only if a trick may start; it stays learned either way).
- **Tricks are a rig overlay, not a pose write:** `play/tricks` held poses → `pet_view::trick` → `PetRig::setMotion`
  (whole-pixel offsets of the pet / head group plus ear tic, tail flick, grin, shut eyes, one-eye wink, star eyes,
  O mouth, tongue; no per-frame scale or
  rotation, which cost ~100 ms/frame). The one transform is the flip's held upside-down pose (`FLIP_UPSIDE_DOWN` in
  `play/tricks.h`). Refused while sick, asleep, eating, hidden, in a game or while the feet are steered.
  Every pose change redraws the pet's box (~50-65 ms under snow), so poses are few and whole-pet steps fewer (a
  native test holds the budget).
