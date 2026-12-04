# CLAUDE.md — giraffegotchi

Tamagotchi-style digital pet on an ESP32 **"Cheap Yellow Display" (CYD)**, ILI9341 240×320 +
XPT2046 touch. PlatformIO / Arduino / C++. It's a **swappable-animal platform**: each animal is
one data descriptor + a part set (animations, biome, food, parts), switchable on-device. Ships six:
giraffe (savanna), groundhog (meadow), flamingo/"frances" (lagoon), cheetah/"spot" (plains),
duck/"waddles" (marsh), panda/"oreo" (bamboo grove — the default species).

## Commands (bun scripts — `bun run help` lists them)

- `bun compile` — build · `bun upload` — flash firmware **and all art** (everything is compiled in; no filesystem) · `bun upload:gift` — gift build
- `bun native` — host unit tests (`pio test -e native`) · `bun monitor` — serial
- `bun run cleanart <sp>` — prep raw art in `img/<sp>/` (bg-remove + align frames; `.backups/` + `cleanart:revert`)
- `bun setup` — one-time `.venv`+Pillow+numpy
- Rule: `bun upload` ships everything (code + compiled-in art). Upright only (no flipped build).
- Partitions: `max_app_4MB.csv` (3.875 MB app, no filesystem, no OTA); NVS keeps its offset, so saves survive a partition change. Build is `-O2` (LVGL software rendering needs it).
- Art flow: raw art → `cleanart` (clean transparent source) → `tools/parts/<sp>.toml` + `cutparts` (parts + props compiled into `src/art/`) → `bun upload`. `docs/PET_PROMPT.md` = the generation prompt; `docs/part-friendly-art.md` = how to draw so it cuts cleanly.
- `bun run cutparts <sp>` (or `all`) — cut `img/<sp>/` poses into rig parts + props (`objects/`) per `tools/parts/<sp>.toml` → generated `src/art/<sp>_{parts,props}.{c,h}` (never hand-edit; fails, writing nothing, if the RAM tier exceeds the 72,000 B arena; `--dry-run` prints the budget).
- `bun run sim` — Mac desktop simulator of the rig (SDL2; `brew install cmake sdl2`). Headless: `bun run sim -- --shot out.png [--emotion sick] [--pointer X,Y] [--press] [--baby] [--away] [--blink 0|1|2] [--mouth 0|1] [--scale 1]`; `bun run sim:shots` → `tools/sim/shots/`. LOOK at the PNGs.

## Architecture (layered, one-way: `main → {render, anim, rig, species, core} → hw`)

- `src/pet.{h,cpp}` + `src/core/{sky,care,text,season}.{h,cpp}` — **core**: pure logic, no hardware, native-tested. (`pet` stayed at `src/`.) `care` = schedule + boot catch-up math; `text` = the NL/EN string table (`tr()`); settings in `include/care_config.h`.
- `src/species/` — `species.h` (Species/AnimSpec/Biome/FoodItem types + Capability), `registry.{h,cpp}`, and each animal as data (`giraffe.cpp`, `groundhog.cpp`, `flamingo.cpp`, `cheetah.cpp`, `duck.cpp`, `panda.cpp`).
- `src/anim/engine.{h,cpp}` — data-driven animation engine (idle/tics, foreground effect pool, food).
- `src/anim/pet_view.{h,cpp}` — **the one pet-write seam**: every pose writer (emotion floor, idle/tic frames, kick, swap, away hide) calls it; it attaches the rig and owns the parts arena.
- `src/rig/` — the **pet rig** (`pet_rig.{h,cpp}`, `part_set.h`, `part_role.h`, `expression.{h,cpp}`): a pet drawn from separate parts (body, head, eyes, mouths, extras) as one container + slot `lv_image`s, created once; breathing, blink, eye-follow, mouth-on-touch, proportions, and an expression per emotion (`expressionFor`: pure, native-tested, exhaustive switch with no `default:` under `-Werror=switch` — a new `Emotion` fails `bun native` until it gets a row). LVGL + libc only (no Arduino), so `tools/sim/` compiles it as-is. Part sets and props (food, snack, ball, daydream objects) are generated into `src/art/<sp>_{parts,props}.{c,h}` as const LVGL images in flash; `face_icon` draws the picker tile from a part set.
- **render** (LVGL 9.6 is the only renderer): `src/ui.{h,cpp}` (scene object tree, procedural art, meters/buttons) + `src/render/{display,draw}` (LVGL display/flush over TFT_eSPI, `DrawCtx` draw helpers). `include/lv_conf.h` configures LVGL.
- `src/ui/` — the **candy chrome** (LVGL-only, the simulator builds it): `theme` (palette, shared styles, Fredoka fonts), `hud` (top bar + heart meters), `actionbar` (round buttons), `fx` (particle pool, picture bubble, celebration banner, ambient drift), `decor` (seasons / special days / birthday layer + props), `icons` + `fonts/` (generated: `bun run icons`, `bun run fonts`).
- `src/io/save.{h,cpp}` — NVS per-species care blocks + active-species id + last-seen UTC (v2, `SAVE_MAGIC` 0x6A, 104 B; a v1 0x69 save migrates once).
- `src/main.cpp` — orchestration: loop, LVGL touch indev, WiFi/NTP, active-species pointer + atomic swap, picker, backlight.

Full detail: `docs/architecture.md`. Build/cut/sim: `docs/development-guide.md`; art rules: `docs/part-friendly-art.md`. Rendering
gotchas: `docs/STATUS.md`. Specs of record: `openspec/specs/`. The original architecture spine (AD-1..15, still cited in code comments) is `openspec/changes/archive/2026-07-01-swappable-animals/design.md` (historical; partly superseded).

## Adding an animal

Data + art, **no engine changes**. Generate art (`docs/PET_PROMPT.md`; part-friendly rules in `docs/part-friendly-art.md`) into `img/<name>/` →
`bun run cleanart <name>` (clean+align) → copy the nearest `tools/parts/<sp>.toml` → `bun run cutparts <name>` → `bun run sim:shots <name>` (look at the PNGs) →
add `src/species/<name>.cpp` (copy `panda.cpp`; incl. an `EGG_<NAME>` look in `src/species/egg_looks.h`) → register in `registry.cpp` → `bun upload`. Full steps: README "Adding an animal".
**AI-agent playbook: `docs/adding-an-animal-agent.md`** (every animal defines its own food, snack + biome).

## Care rules (kind-care-rules; full spec `openspec/specs/care-rules/`)

The pet **never dies and never punishes**. All rules live in `Pet` (core, native-tested); `main` only feeds wall-clock facts.
- **World clock**: needs/poop/sick timers run on world time — paused at night (bedtime..wake from `care_config.h`, 20:00–07:00) and at grandma's, **1/4 speed at school** (Mon–Fri 08:30–15:30). Needs empty in ~8 h awake; poop every 70 min costs 15 Hygiene, also at the 4-poop cap.
- **Sick** after 2 h world at Hunger/Hygiene 0, and it *stays* sick until medicine or 2 care actions. **Grandma** after 24 h sick (world paused, pet hidden); HOME brings it back with every need ≥ 50, nothing lost. No death of any kind.
- **Meal** fills Hunger; **snack** +Fun/+Hunger/+2 weight; play −1 weight (weight 10..40, no penalty). Context button: HOME (away/school) > MEDS (sick) > BED (night, untucked) > SNACK.
- **Bedtime**: BED tucks in + dims the screen; untucked for 60 min → Grumpy (mood only, sad pose) for 30 min after wake.
- **Boot catch-up** (NTP only): night 0, school 1/4, cap 4 h world, never below 25; "I napped" if off ≥ 15 min. Heartbeat save keeps last-seen ≤ 5 min stale. **No NTP**: no school/night/catch-up, last-seen 0, nap after 2 h untouched.
- `DEBUG_KEYS` (`PLATFORMIO_BUILD_FLAGS=-DDEBUG_KEYS bun upload`): `F` +1 h, `D`/`N` force day/night, `S` force school, `b` tuck in, `K` 8 h catch-up, `x` snack, `m` medicine, `H` call home, `i` state, `L` language, `e` cycle a forced emotion (rig expressions), `a` hide/show the pet (away), `g` +1 life day (stages and parties; `[life] DEBUG: +1 day`), `l` print life counters/style/rate/nap, `r` cycle a forced style flourish (off/sparkly/sporty/sleepyhead/foodie), `E` reset life (panda = egg, others unstarted) and restart, `W` egg warmth 99 (hatches next step), `u` egg +25 warmth (cracks at 33/66/90), `Z` next idle stage now (doze > dim > dark; `[power]` lines), `w` 10 s synthetic finger sweep, `v` start a catch round (synthetic finger sweeps it), `j` start the memory game and auto-solve it, `[rig]` frame-time line every 3 s (+ the pet's own draw ms, `[rig] head anchor` 1/s, `[rig] idle <pose>`). `-DPOWER_NO_SLEEP` (not `NO_SLEEP`: ESP-IDF's rtc.h has an enum of that name) keeps the power chain at Dimmed (never dark): serial input cannot wake light sleep, so **use `POWER_NO_SLEEP` with `DEBUG_KEYS` for long serial sessions**. `-DPOWER_TEST_TIMER_MS=N` adds a silent timer wake every N ms while dark (unattended checks of the dark path); `serial:capture --boot "t:0.3"` presses BOOT through DTR and wakes a dark board. Any debug key except `Z`/`i`/`l` counts as idle activity. `-DDEBUG_OFFLINE` skips WiFi (nap after 20 s). `-DLIFE_DEMO` makes a life day last 3 minutes (the calendar is ignored; baby -> grown-up in about 20 minutes).

## Invariants / gotchas (these bite — don't relearn them)

- **Nothing species-specific outside the `Species` descriptor** (paths, geometry, anchors, palette, props, food).
- **Every animal defines its OWN food, snack + biome** (project rule — no drawn-apple fallback, no borrowed world). The snack (`Species::snack`, 32 px) is a treat that must look different from the meal (FEED drops `food`, SNACK drops `snack`). `FoodItem.img == nullptr` safely draws nothing, so the descriptor can ship before the art. The snacks, the giraffe's acacia, the duck's bread and the cheetah's and duck's daydreams (happy wishes only: never prey or an X-eyed creature) are drawn in code by `tools/pixel_props.py` (→ `img/<sp>/objects/`, then cut); the drink glass is pixel art drawn at runtime by `src/ui/drink.cpp` (universal).
- **The picker tile is the animal's face**, drawn from its part set (`rig/face_icon`, scaled, straight from flash: no decode, no buffer). The picker is built on `lv_layer_top()` when opened and deleted when closed; the scene (`ui::sceneRoot()`) is hidden while it's open. Layout is LVGL flex (4-column row-wrap grid), pagination via "more".
- **Art is compiled in as const LVGL images** (RGB565A8, in flash): no filesystem, no PNG decode, no `data/`, no transparency key (alpha is real from the cut). Never hand-edit `src/art/*`; fix the toml or the art and re-cut.
- **The cut downscales by per-pixel majority vote over one shared palette per animal** (`tools/cut_parts.py`), then hard alpha: flat pixel art keeps exact colours and 1-px outlines. Don't swap in a blurring resample (LANCZOS) or dither.
- **One pet writer per frame**, priority `kick > tic > emotion` (the pet is hidden while not Home), and **every pet write goes through `pet_view`**. Foreground effects (`anim::buildForeground` pool) are separate LVGL objects in front of the pet and never touch the pet's parts.
- **Every species has a part set** (`Species::parts` is required, non-null): the rig draws the animal. Away (school/grandma) = `pet_view::setVisible(false)`, never a pose.
- **The parts arena** is ONE 72,000 B block (`ARENA_BYTES` in `main.cpp`), allocated FIRST at boot and never realloc'd or freed. `PetRig::attach` copies the active animal's RAM-tier parts into it (largest first, 4-byte aligned, ~8 ms); flash-tier parts draw from the `const` data. The cut tool refuses a set whose RAM tier exceeds `arena_bytes`. Only a species swap touches the arena (the picker no longer does).
- **Rig rendering rules (no PSRAM)**: never set opacity / transform / scale styles on the rig container or a parent (full-area layer malloc); scale only per `lv_image`; whole-pixel moves at scale 256.
- **Animations attach to `pet_view::anchors()`** (the live rig head/mouth; the descriptor's fixed anchors are the fallback while the rig is not placed), and tell the rig what to watch / when to chomp with per-frame cues (`pet_view::lookAt`, `mouthCue`), cleared after each `pet_view::tick()`. `petHeadAnchor(x, y, halfW)` is the public head anchor (false while hidden). Idle frames and kicks map to rig motions (`PetRig::playIdle`, `setBody`); `showEmotion` resets both.
- **Every invalidated area costs a full scene pass**, whatever its size (measured: six tiny sleep-Z areas a frame cost ~20 ms). Several small movers changing every frame are expensive: group them in one object and invalidate only on whole-pixel changes (the sleep Z's: one box, 10 fps steps, 48 → 26 ms frames).
- **No direct panel draws.** Only the LVGL flush in `render/display.cpp` touches the TFT; everything else is an LVGL object or a custom-draw callback.
- **Dark = light sleep, never deep sleep** (power-saving D1/D5/D6): RAM, LVGL and the rig stay, no reboot. All dark work happens at ONE point, `powerDarkPoint()` at the top of `loop()` (`power::Idle` only latches the stage; it also runs from `touchRead` inside `lv_timer_handler`). Enter: save, `Serial.flush`, backlight 0 (LEDC duty 0: no PWM runs during sleep), `display::sleep()`. Panel sleep/wake only through `render/display` (`sleep`/`wake`/`on`). Leave: invalidate the screen, `lv_refr_now`, DISPON, THEN the backlight (never light a stale frame). While dark nothing renders (`lvglPass`); a wake falls through into a dark loop pass so `pet.update(now - lastTick)` charges the gap before anything is shown.
- **Touch wake rules (the spike, `measurements.md` §5)**: never a bare `gpio_wakeup_enable(36, LOW_LEVEL)` — `gpio_intr_disable(36)` first (else the touch library's ISR storms on a held finger), and after the wake `gpio_wakeup_disable` + `gpio_set_intr_type(NEGEDGE)` + `gpio_intr_enable`. The waking edge is lost, so confirm with `ts.isrWake = true; ts.touched()` (before the panel wake); BOOT with `digitalRead(0) == LOW`. A rejected sleep (`ESP_ERR_SLEEP_REJECT`, a pin already low) is a GPIO wake (run the confirm). Unconfirmed wakes are silent (dark again, counted, logged).
- **The waking tap is swallowed**: after a touch wake from Dark, `touchRead` reports RELEASED (and `s_touchDown` false) until a ≥ 100 ms raw release; Dozing/Dimmed taps act. **The backlight is lit in one place per path**: GPIO21 is driven low as the first statement of `setup()` (no `TFT_BACKLIGHT_ON`: TFT_eSPI never touches it), then lit after the first frame (`setup()` end, setup mode's first frame, `leaveDark`). Every write logs `[power] backlight N`.
- **Objects are created once at boot** and only shown/hidden/moved (`draw::obj`, `draw::show`); never create per frame. The picker is the one exception (built on open).
- **After rewriting a RAM image buffer call `lv_image_cache_drop` + re-set the src** (the kick ball: `reloadBall()` in `main.cpp` does it). Props are otherwise const flash images: food and daydream objects draw straight from flash; only the 80×80 kick ball is copied to RAM (it rotates every frame).
- **Custom draw callbacks must cull every primitive against the clip area** — LVGL calls them once per invalidated area per 24-row chunk; the `draw::` helpers (`render/draw.h`) cull for you. (Spike: unculled 185 ms → culled 45 ms busy frame.) Keep procedural art cheap.
- **Heap is tight (no PSRAM): no per-frame or per-animation big mallocs.** An LVGL assert logs `[lv-assert]` and restarts (`lvAssertHook`).
- **WiFi/NTP (`syncTime`) runs BEFORE LVGL init** — the WiFi driver needs the heap; built after LVGL's objects it failed to init. The parts arena is allocated before both.
- **Effects allocate nothing at runtime; no layered opa/scale on composite widgets** (`src/ui/fx`, `decor`): every object is created once at boot and only moved/shown/hidden, motion comes from the loop clock (no `lv_anim`), and opacity/scale on a widget with children makes LVGL allocate a draw layer (heap spike). Controls take colours/fonts only from `theme`.
- **One versioned NVS slot per feature.** Care is `"pet"` (v2), life is `"life"` (v1). Life versions migrate records forward, never reset them; neither blob touches the other. Registry slots are **append-only** (both blobs index by slot). A pet's **stage is monotonic**: `life::refresh` only ever raises it, so a wrong clock can't shrink her pet.
- **Display on HSPI, touch on VSPI** (separate buses); upright only (`setRotation(1)`).
- Species swap is **latched, applied only at the top of `loop()`** (atomic; no frame straddles two species). The arena is never realloc'd on swap; the rig re-attaches.

- **Play (play-and-games)**: ONE pet hit object (`ui/pethit`) classifies every touch on the pet (cuddle rub / tap / bath), never per-feature hit tests. ONE interaction mode at a time (`s_mode`: Normal, Bath, Bedtime, Menu, Catch, Memory; `setMode` exits the old before entering the new). Games freeze the care clock in orchestration (`loop()` skips decay; `lastTick` resets on exit), not in `Pet`. Play points, learned tricks and bests live in their own NVS key `"play"` (`io/play_save`, versioned, per species slot), never in the care blob. **Tricks are a rig overlay, not a pose write**: `play/tricks.cpp` keyframes -> `pet_view::trick` -> `PetRig::setMotion`. Keep them cheap: HELD poses (no tween), whole-pixel offsets of the pet / head group plus the rig's ear tic, tail flick, grin, shut eyes; no per-frame scale or rotation (LVGL's software transform path cost ~100 ms/frame). Every pose change redraws the pet's box (~50-65 ms under snow), so poses are few and whole-pet steps fewer (native test budget). The one transform is the flip's held upside-down pose (`FLIP_UPSIDE_DOWN`; anchors are false meanwhile, so the gift hides). Refused while sick, asleep, eating, hidden, in a game or while the feet are steered. Debug key `t` grants both tricks and performs them.

## Setup mode (first-time-setup)

- Boot gate in `main.cpp` `setup()`: no completed settings (NVS namespace `"setup"`, key `"cfg"`, `src/io/settings.*`) or a settings request -> `src/setup/setup_mode.cpp` (AP + captive portal + gzipped bilingual page `src/setup/portal.html`, Wi-Fi check, Later), which never builds the pet and always leaves by restart.
- **Wi-Fi only in setup mode or the one-shot at boot** (`syncTime`, with the stored network). Settings come back via the picker's gear (3 s hold) or BOOT (3 s release).
- **Factory reset** = `settings::factoryReset()` (`nvs_flash_erase()` + restart): BOOT 10 s -> erase screen -> hold 3 s, or the page's reset form (type WISSEN/ERASE). Wipes settings and every pet key.
- `.env` is only a developer seed (`SEED_*`, `SETUP_SKIP=1`); `[env:gift]` injects nothing. **Gifting: `bun erase` then `bun upload:gift`.** NVS is unencrypted. Never hold BOOT while switching on (download mode).
- Debug keys (`-DDEBUG_KEYS`, `PLATFORMIO_BUILD_FLAGS=-DDEBUG_KEYS bun upload`) are listed in the glow-up overnight log; `X` forgets the settings (re-seed on a dev build) and never leave a board with `complete=0`.

- **The growing-up party waits for home + awake + touch**: `stage > celebrated` alone never plays it. Until it plays the rig stays at the `celebrated` stage's size and the gift is not worn; needs already follow the real `stage`. The commit (`celebrated`, gift bits for every skipped stage, save) happens at the gift pop, so a power cut mid-party replays it. The worn gift is the highest `gifts` bit (`life::wornGift`); `ui/gift.cpp` draws it procedurally (no art) at `petHeadAnchor`.

## Testing

- `bun native` — Unity tests over the pure core and the rig's expression table (hardware-free; the automated safety net; 120 test cases at last count). Keep core hardware-free.
- render/anim/main are hardware-bound → look-check the rig on the Mac (`bun run sim:shots`), then verify on-device (Elliot flashes + watches; serial traces `[daynight]`/`[care]`/`[save]`/`[swap]`/`[heap]`). Behavior-neutral A/B baseline: `openspec/changes/archive/2026-07-01-swappable-animals/baseline.md`.

## State (2026-12-04)

Six species (giraffe, groundhog, flamingo "frances", cheetah "spot", duck "waddles", panda "oreo" = default), each with its own biome, food, snack, egg look and part set. The glow-up run (a gift for a 9-year-old) implemented and archived, merged to `main` and pushed (2026-12-04, also on branch `glow-up`): kind-care-rules, pet-parts-rig, first-time-setup, parts-all-animals, candy-redesign, hatch-and-grow, play-and-games (`openspec/changes/archive/2026-12-04-*`), plus the frame-time fix (`openspec/runs/2026-12-04-glow-up/frame-time-regression.md`). `bun native` = 106 tests. Main specs: `openspec/specs/` (12). **`grove-and-rooms` is ON HOLD** (the user's call): proposed, not started.

Open questions and the on-device "morning checks" (touch and visuals nobody has seen yet): `openspec/runs/2026-12-04-glow-up/overnight-log.md`. The earlier LVGL migration (`2790dfe`) is on `main`.

## Working style

Elliot: work story-by-story, commit per story, verify on the physical device, often edits art
in parallel. Direct + momentum. Commit/push only when asked. End commit messages with the
`Co-Authored-By` trailer.
