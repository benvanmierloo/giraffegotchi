# Giraffegotchi — Project Status & Handoff

_Last updated: 2026-12-03 (§3 rewritten for the LVGL renderer; other sections are older and partly historical)._

A Tamagotchi-style digital pet (a giraffe) running on an **ESP32 "Cheap Yellow Display" (CYD)**.
This doc is the single source of truth to resume work in a fresh session.

---

## 1. Hardware & toolchain

- **Board:** ESP32-2432S028R (CYD) — ILI9341 240×320, landscape (rotation 1 → 320×240). Resistive touch XPT2046.
- **Framework:** Arduino via **PlatformIO** (`platformio.ini`).
- **Display:** LVGL 9.6 rendering, flushed over TFT_eSPI on **HSPI** (`-DUSE_HSPI_PORT=1`). Touch XPT2046 on its **own VSPI bus** (separate from display — critical).
- **Sprites:** PNGs on **LittleFS**, decoded with **PNGdec**.
- **Serial port:** currently `/dev/cu.usbserial-110` (was `-310`; the CH340 number changes per USB slot — always re-check with `ls /dev/cu.*usbserial*`).

### Build / flash / test commands
```bash
pio test -e native                                   # run pet-logic unit tests (32 tests)
pio run -e esp32dev                                  # compile firmware
pio run -e esp32dev -t uploadfs --upload-port <PORT> # flash sprites (data/) to LittleFS
pio run -e esp32dev -t upload   --upload-port <PORT> # flash firmware (auto-resets board)
```
- **`uploadfs` is only needed when sprites in `data/` change.** Firmware-only changes just need `upload`.
- After `uploadfs`, tap **RST** (or trigger a redraw) — the firmware reads each PNG from flash on draw.
- Port "busy or doesn't exist" almost always = board unplugged or a serial monitor holding it.

### Sprite conversion (needs Python + Pillow)
```bash
python3 -m venv /tmp/gg_venv && /tmp/gg_venv/bin/pip install pillow
/tmp/gg_venv/bin/python tools/prep_sprite.py    # img/*.png -> data/giraffe_*.png
```

---

## 2. Repo map

| File | Role |
|---|---|
| `src/pet.h` / `pet.cpp` | **Pure** game logic (no hardware). 4 stats, poop, emotion resolution. Unit-tested. |
| `src/ui.h` / `ui.cpp` | All drawing: sprites, scene, meters, buttons, animation primitives. |
| `src/main.cpp` | Orchestration: setup, loop, touch, animation state machines. |
| `test/test_pet/test_pet.cpp` | 32 native Unity tests for `Pet`. |
| `tools/prep_sprite.py` | Converts AI art (`img/*.png`) → CYD sprites (`data/`). `EMOTIONS` + `FRAMES` (happy2/3, kick1/2) → 150×160 giraffe sprites; `OBJECTS` (beach_ball) → square prop sprites via `prep_object()`. |
| `tools/gen_giraffe.py` | Old PIL fallback art generator (superseded by AI sprites). |
| `img/*.png` | Source AI pixel-art (1254×1254): emotions + extra frames (happy2/3, kick1/2). |
| `img/objects/*.png` | Source art for props (beach_ball, kite). |
| `data/giraffe_*.png` | Final 150×160 giraffe sprites (magenta key) flashed to LittleFS. |
| `data/beach_ball.png` | 80×80 prop sprite (magenta key). |
| `docs/PET_PROMPT.md` | The AI image-gen prompt used to make new giraffe sprites (keep style consistent). |

---

## 3. Architecture & hard-won gotchas

### Pet model (`pet.*`) — pure, testable
- **4 stats** (`StatId`: Hunger, Thirst, Fun, Hygiene), array-backed, all 0–100, shared decay loop.
- **Actions:** `feed/drink/play/clean/read`. Each care action clamps to 100 and resets the Excited window.
- **Poop:** spawns on a timer (`POOP_INTERVAL_MS=30000`), each spawn drops Hygiene by `POOP_SPAWN_PENALTY=15`; `clean()` removes all poop + restores Hygiene. Cap `MAX_POOP=4`.
- **Emotions** (priority order in `emotion()`): Reading > Excited > Sick(hunger or hygiene empty too long) > Sad(hunger<15) > **lowest stat below 30** → Hungry/Thirsty/Bored/Dirty (ties break by StatId order) > Sleepy(idle 60s) > Happy.
- Backward-compatible constructor `Pet(hunger, thirst=100, fun=100, hygiene=100)` keeps old tests valid.

### Sprite pipeline (`prep_sprite.py`) — read this before touching art
- Each sprite is **150×160 with a solid magenta background** (`0xF81F` → RGB `(248,0,248)`), a **transparency key**. The firmware turns it into real alpha when it **decodes** the PNG (`render/sprite.cpp`: first pixel = key → alpha 0 in an RGB565A8 buffer), so the scene (clouds/birds/grass) shows through behind the pet's actual silhouette. Nothing at render time knows about magenta.
- **Background is removed by flood-fill from the image border**, NOT by color-keying every cyan pixel. This keeps interior giraffe pixels that happen to match the source bg colour (e.g. the sick giraffe's pale tint) — otherwise they become transparent holes.
- Downscale = **LANCZOS, then RE-HARDEN alpha to 1-bit** (`_downscale`), at **PX=1 (full-res, no chunk)**. NEAREST *dropped* thin features (dream shapes were unrecognizable blobs); LANCZOS averages them in, and re-thresholding alpha keeps edges crisp so soft pixels can't blend toward magenta (pink fringe). Don't revert to NEAREST.
- Sprites saved as **adaptive palette-64 PNG** (`save_sprite`, `dither=NONE`) — ~4× smaller than truecolor so full-res fits the flash budget (~40%); PNGdec decodes indexed PNGs on-device. `dither=NONE` is load-bearing: dithering scatters the magenta key into the art.
- Magenta must not appear inside any silhouette (it would punch a hole). If a future sprite legitimately needs magenta, change the key in `prep_sprite.py` (`MAGENTA_RGB`); the firmware reads the key from the first decoded pixel.

### Renderer: LVGL 9.6 (the only renderer — `ui.cpp`, `render/{display,draw,sprite}`, `include/lv_conf.h`)
Everything on screen is an **LVGL object**; only the flush callback in `render/display.cpp` writes pixels to the panel. LVGL owns invalidation, clipping, alpha blending, z-order and rotation, so there is no hand compositing (no dirty rects, key-skip blits, byte-swap-in-canvas, erase-by-restore or in-box/out-of-box split).

- **Object tree** (back to front, created ONCE at boot — `ui::buildScene`, `anim::buildForeground`, `ui::buildControls`, plus the ball/kite/sparkles in `main.cpp`):
  screen → **scene root** (`ui::sceneRoot`) → sky layer [custom draw: sky/ground split at `horizonY`, stars] → celestial (sun/moon) → trees layer → clouds ×2 → birds ×3 → fireflies ×12 → wandering butterfly → poops ×4 → grass layer [custom draw] → **pet `lv_image`** → foreground pool [food image, apple, glass, sleep Z's, dream cloud + dream image, play butterfly, bubbles] → ball (rotating `lv_image`) → kite → clean sparkles; then **controls** [4 × `lv_bar` meter + label, 5 × `lv_button`, BOOK hit container]; the **picker** lives on `lv_layer_top()` (built on open, deleted on close).
- **Custom-draw layers/objects** (`LV_EVENT_DRAW_MAIN`) draw in screen coords through `DrawCtx` + `draw::fillRect/fillCircle/fillEllipse/fillTriangle/line/pixel/circle`. LVGL calls them once per invalidated area per 24-row draw-buffer chunk, so every primitive **culls against the clip area** first (spike: 185 ms → 45 ms busy frame). Keep procedural art cheap.
- **Pooled movers**: clouds, birds, fireflies, butterfly, poop, food/glass/Z's/dream/bubbles, ball, kite, sparkles are fixed objects. Moving = `lv_obj_set_pos`; showing/hiding = `draw::show` (flag toggle). **Never create objects per frame** (the picker is the one build-on-open exception). A species swap creates/frees nothing — layers read the active biome on each draw.
- **Z-order is creation order.** Foreground objects are created after the pet, so food, Z's, the dream bubble and the ball sit in front of it and cross its box with no split code; grass is behind it, so it shows around the legs.
- **Sprites**: PNGdec decodes each PNG line to little-endian RGB565 into an owned **RGB565A8** buffer (colour plane, then 8-bit alpha plane = 3 B/px), wrapped in an `lv_image_dsc_t` (`SpriteBuf`). The key (first pixel) becomes alpha 0. `sprite::decode` then calls `lv_image_cache_drop` + re-sets the image src, so a rewritten buffer is picked up and invalidated. Decodes run between `lv_timer_handler` calls, so LVGL never sees a half-written buffer. `sprite::decodeOpaque` makes plain RGB565 (key → fill colour) for picker icons.
- **Pose buffer**: ONE RGB565A8 buffer (max species size, 72 KB), allocated first at boot, never reallocated on a swap. One writer per frame: `dead > kick > tic > emotion`. Foreground effects never write it.
- **Display**: one 320×24 partial draw buffer (15 KB, `LV_DISPLAY_RENDER_MODE_PARTIAL`), blocking SPI flush via `setAddrWindow` + `pushPixels` with TFT_eSPI `setSwapBytes(true)` (LVGL renders little-endian RGB565), `lv_tick_set_cb(millis)`, `LV_DEF_REFR_PERIOD` 33 ms, `lv_timer_handler()` once per `loop()`. Built `-O2`.
- **Touch**: LVGL pointer indev over the XPT2046 (calibrated `map()`, `p.z > 0` ghost filter). Reports **raw** pressed/released — no debounce, because fast-mash die/revive needs distinct press edges. Read timer 10 ms (~100 Hz). Wake-on-tap is in the read callback, so the tap still reaches the widget. Care buttons + BOOK fire on `LV_EVENT_PRESSED`; BOOK sits in a transparent hit container (`ui::BOOK_HIT`, 256,182 64×58) and its 800 ms hold-to-open-picker uses a grace-tolerant tracker in `loop()` (160 ms dropout grace), not `LV_EVENT_LONG_PRESSED`.
- **Meters**: four `lv_bar`s (own colour, red below `Pet::LOW_THRESHOLD`), updated only when a stat changes.
- **Picker**: full-screen container on `lv_layer_top()`, flex 4-column row-wrap grid of tiles (64×64 icon + name) + back/"more". Scene hidden while open; icons decoded opaque into the pose-buffer arena (8 KB each, ≤ 8 per page); on close `sprite::reload` re-decodes the pose. "swapping..." label + `lv_refr_now(nullptr)` before the latched swap applies at the top of `loop()`.

### Play animations (rotate per PLAY press) & happy-face variety
- **`PLAY` cycles** `PLAY_BUTTERFLY → PLAY_BUBBLES → PLAY_KITE → PLAY_KICK` (`s_playKind`), each with its own duration in `PLAY_MS[]`.
- **Butterfly / bubbles** → pooled foreground objects in front of the pet's head.
- **Kite** → a custom-draw object at a **fixed y32** (the only gap between the meters and the clouds); swoops horizontally.
- **Kick** → "owns" the pose buffer: `tickKick` decodes `kick1` (windup/recover) / `kick2` (extend) / the normal pose. The **beach ball** is one rotating `lv_image` (80×80 RGB565A8, its own `SpriteBuf`, pivot at centre; `lv_image_set_rotation` in 0.1° units) in front of everything: rolls in from the right, rests ~0.5 s at the foot, then is volleyed up-right across the pet box as one continuous object. The ball buffer is **only decoded for kick**, and the daydream borrows it (`anim::setDreamScratch`).
- **Happy variety:** while Happy, the engine re-decodes the pose to the idle-rotation frames / tics (`tickIdle`); the decode invalidates the pet image — no extra redraw.

### GOTCHAS (cost real debugging time — don't relearn the hard way)
- **Byte order:** `PNG_RGB565_LITTLE_ENDIAN` decode (LVGL-native) + `setSwapBytes(true)` in the flush. Other combos give scrambled/negative colours.
- **Cull in every custom draw** (clip area) — unculled it was 4× slower. The `draw::` helpers do it; raw `lv_draw_*` calls don't.
- **Rewriting a sprite buffer** without `lv_image_cache_drop` + re-setting the src shows the stale image (use `sprite::decode`).
- **Heap (no PSRAM, ~320 KB)**: no per-frame/per-animation big mallocs. A 12 KB malloc per daydream fragmented the heap until LVGL's draw-time malloc asserted; the daydream now borrows the ball buffer. An LVGL assert logs `[lv-assert]` and restarts (`lvAssertHook`); `[heap]` lines log free / largest block / min-free.
- **WiFi/NTP runs BEFORE LVGL init** — the WiFi driver needs ~55 KB; after LVGL's object tree was built it failed to init its rx buffers. WiFi is switched off after the one-shot sync.
- **LittleFS partition** is 1.875 MB (`no_ota.csv`); `prep_sprite.py FS_BUDGET = 0x1E0000` fails the prep if over.

### Key screen coordinates
- Giraffe sprite (pet image) footprint: `x 85–235, y 34–194` (content starts at **y38** = horn tips). Box edges `BOX_L=85`, `BOX_R=235`.
- Meters: top row, `y 8–~24`. Buttons: `y 198–236` (FEED/DRINK/PLAY/CLEAN/BOOK, 60px each).
- Horizon: `y 165`. Poop slots: left ~`x48`, right ~`x264` (lower ground). Sun: `~(288,52) r16`.
- Play lanes: kite fixed at `y32` (meter↔cloud gap); sleep Z's `x≈202–216` (foreground pool objects); kick ball rests at `(195,150)`, r40.

---

## 4. Features built (all working on hardware)

- **Care model:** Hunger / Thirst / Fun / Hygiene meters (top row, turn red when low) + on-screen poop.
- **5 action buttons:** FEED, DRINK, PLAY, CLEAN, BOOK(read).
- **10 emotion sprites** + **3 happy-face variants** (happy/2/3 cycled on a timer) + **2 kick poses**.
- **Action animations:** eat (apple→mouth), drink (glass→gulps), clean (sparkle poof), sleep (rising Zzz beside the head), reading state, excited reactions.
- **PLAY rotates 4 mini-games:** butterfly flutter, rising bubbles, swooping kite, and a **kick** (rolling, spinning beach-ball that he volleys away).
- **Savanna scene:** sky + golden ground + sun + 2 acacia trees + **layered swaying grass** (3 depth rows, incl. grass behind the giraffe's legs) + **drifting clouds & flapping birds**.
- **True silhouette occlusion, flicker-free:** clouds/birds/grass pass behind the pet's actual shape (real alpha); foreground items (food, Z's, ball) sit in front — all via LVGL z-order (see §3).
- **32 passing unit tests** for all pet logic.

---

## 5. Current state

- **Branch:** `main`, pushed to `git@github.com:elliotboney/giraffegotchi.git`.
- **LVGL renderer** (branch `lvgl`, change `migrate-render-to-lvgl`): replaced the custom compositor; code complete, pending on-device sign-off. See §3. Rotating PLAY (butterfly/bubbles/kite/kick) with a spinning beach ball, grass behind the legs, happy-face variety.
- **Next sprite slot:** a kick/nudge variant is already wired as PLAY kind #4 (`kick1`/`kick2`). To add more props (e.g. the kite as art instead of primitives), drop the source in `img/objects/`, add to `OBJECTS` in `prep_sprite.py`, re-run prep + `uploadfs`.
- Everything above is committed and on the device.

---

## 6. Backlog ideas (not started)
- **Day/night cycle** — shift sky colour over time, arc the sun, stars at night. (Pairs well with clouds.)
- **Sound** — CYD has a speaker pin (GPIO 26); beeps for actions/moods.
- **Persistence** — save stats to NVS/flash so the pet survives reboot.
- More food types; tree-canopy bird landings; etc.

---

## 7. Loose ends
- `docs/other_giraffes/` holds local reference art and is **gitignored** (kept out of history on purpose).
- **Perf headroom:** the pet area is re-rendered whenever grass behind its legs sways (150×160 alpha blend). Measured busy frame ~33–37 ms at `-O2` (spike, `openspec/changes/migrate-render-to-lvgl/baseline.md`). If it gets tight: gate grass sway behind the pet to every other frame.
- **Heap:** pose buffer (72 KB RGB565A8), ball buffer (~19 KB), draw buffer (15 KB), food/LVGL objects. No PSRAM; see the `[heap]` serial lines and the heap rules in §3.
- `img/objects/kite.png` exists as art but the in-game kite is still drawn with primitives.
</content>
