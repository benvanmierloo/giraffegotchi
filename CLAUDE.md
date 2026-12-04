# CLAUDE.md — giraffegotchi

Tamagotchi-style digital pet on an ESP32 **"Cheap Yellow Display" (CYD)**, ILI9341 240×320 +
XPT2046 touch. PlatformIO / Arduino / C++. It's a **swappable-animal platform**: each animal is
one data descriptor (sprites, animations, biome, food), switchable on-device. Ships six:
giraffe (savanna), groundhog (meadow), flamingo/"frances" (lagoon), cheetah/"spot" (plains),
duck/"waddles" (marsh), panda/"oreo" (bamboo grove — the default species).

## Commands (bun scripts — `bun run help` lists them)

- `bun compile` — build · `bun upload` — flash firmware · `bun uploadfs` — flash sprites (`data/`)
- `bun flash` — firmware + sprites · `bun native` — 62 unit tests · `bun monitor` — serial
- `bun run cleanart <sp>` — prep raw art in `img/<sp>/` (bg-remove + align frames; `.backups/` + `cleanart:revert`)
- `bun prep [species]` — sprite conversion (`img/<sp>/` → `data/<sp>/`) · `bun setup` — one-time `.venv`+Pillow+numpy
- Rule: `bun upload` for code changes; `bun flash`/`uploadfs` when `data/` sprites changed. Upright only (no flipped build).
- Partitions: `no_ota.csv` (2 MB app, LittleFS 1.875 MB @0x210000, no OTA); first flash after the repartition must be `bun flash`. Build is `-O2` (LVGL software rendering needs it).
- Art flow: raw art → `cleanart` (clean transparent source) → `prep` (sprites). `docs/PET_PROMPT.md` = the generation prompt.
- `bun run cutparts <sp>` — cut rig parts from `img/<sp>/` per `tools/parts/<sp>.toml` → generated `src/art/<sp>_parts.{c,h}` (never hand-edit; fails, writing nothing, if the RAM tier exceeds the 72,000 B arena).
- `bun run sim` — Mac desktop simulator of the rig (SDL2; `brew install cmake sdl2`). Headless: `bun run sim -- --shot out.png [--emotion sick] [--pointer X,Y] [--press] [--baby] [--away] [--blink 0|1|2] [--mouth 0|1] [--scale 1]`; `bun run sim:shots` → `tools/sim/shots/`. LOOK at the PNGs.

## Architecture (layered, one-way: `main → {render, anim, species, core} → hw`)

- `src/pet.{h,cpp}` + `src/core/{sky,care,text,season}.{h,cpp}` — **core**: pure logic, no hardware, native-tested. (`pet` stayed at `src/`.) `care` = schedule + boot catch-up math; `text` = the NL/EN string table (`tr()`); settings in `include/care_config.h`.
- `src/species/` — `species.h` (Species/AnimSpec/Biome/FoodItem types + Capability), `registry.{h,cpp}`, and each animal as data (`giraffe.cpp`, `groundhog.cpp`, `flamingo.cpp`, `cheetah.cpp`, `duck.cpp`, `panda.cpp`).
- `src/anim/engine.{h,cpp}` — data-driven animation engine (pose floor, tics, foreground effect pool, food).
- `src/anim/pet_view.{h,cpp}` — **the one pose-write seam**: every pose writer (emotion floor, idle/tic frames, kick, swap, picker close, away hide) calls it; it branches once on `activeSpecies().parts`: sprite decode into the pose buffer, or the rig.
- `src/rig/` — the **pet rig** (`pet_rig.{h,cpp}`, `part_set.h`, `part_role.h`, `expression.{h,cpp}`): a pet drawn from separate parts (body, head, eyes, mouths, extras) as one container + slot `lv_image`s, created once; breathing, blink, eye-follow, mouth-on-touch, proportions, and an expression per emotion (`expressionFor`: pure, native-tested, exhaustive switch with no `default:` under `-Werror=switch` — a new `Emotion` fails `bun native` until it gets a row). LVGL + libc only (no Arduino), so `tools/sim/` compiles it as-is. Part sets are generated (`src/art/<sp>_parts.{c,h}`).
- **render** (LVGL 9.6 is the only renderer): `src/ui.{h,cpp}` (scene object tree, procedural art, meters/buttons) + `src/render/{display,draw,sprite}` (LVGL display/flush over TFT_eSPI, `DrawCtx` draw helpers, PNG → RGB565A8 decode). `include/lv_conf.h` configures LVGL.
- `src/ui/` — the **candy chrome** (LVGL-only, the simulator builds it): `theme` (palette, shared styles, Fredoka fonts), `hud` (top bar + heart meters), `actionbar` (round buttons), `fx` (particle pool, picture bubble, celebration banner, ambient drift), `decor` (seasons / special days / birthday layer + props), `icons` + `fonts/` (generated: `bun run icons`, `bun run fonts`).
- `src/io/save.{h,cpp}` — NVS per-species care blocks + active-species id + last-seen UTC (v2, `SAVE_MAGIC` 0x6A, 104 B; a v1 0x69 save migrates once).
- `src/main.cpp` — orchestration: loop, LVGL touch indev, WiFi/NTP, active-species pointer + atomic swap, picker, backlight.

Full detail: `docs/architecture.md`. Build/flash/art: `docs/development-guide.md`. Rendering
gotchas: `docs/STATUS.md`. Plan of record: `_bmad-output/planning-artifacts/` (spine AD-1..15).

## Adding an animal

Data + art, **no engine changes**. Generate art (`docs/PET_PROMPT.md`) into `img/<name>/` →
`bun run cleanart <name>` (clean+align) → `bun prep <name>` → add `src/species/<name>.cpp`
(copy `groundhog.cpp`) → register in `registry.cpp` → `bun flash`. Full steps: README "Adding an animal".
**AI-agent playbook: `docs/adding-an-animal-agent.md`** (every animal defines its own food + biome).

## Care rules (kind-care-rules; full spec `openspec/specs/care-rules/`)

The pet **never dies and never punishes**. All rules live in `Pet` (core, native-tested); `main` only feeds wall-clock facts.
- **World clock**: needs/poop/sick timers run on world time — paused at night (bedtime..wake from `care_config.h`, 20:00–07:00) and at grandma's, **1/4 speed at school** (Mon–Fri 08:30–15:30). Needs empty in ~8 h awake; poop every 70 min costs 15 Hygiene, also at the 4-poop cap.
- **Sick** after 2 h world at Hunger/Hygiene 0, and it *stays* sick until medicine or 2 care actions. **Grandma** after 24 h sick (world paused, pet hidden); HOME brings it back with every need ≥ 50, nothing lost. No prank death (fast-mash gag removed).
- **Meal** fills Hunger; **snack** +Fun/+Hunger/+2 weight; play −1 weight (weight 10..40, no penalty). Context button: HOME (away/school) > MEDS (sick) > BED (night, untucked) > SNACK.
- **Bedtime**: BED tucks in + dims the screen; untucked for 60 min → Grumpy (mood only, sad pose) for 30 min after wake.
- **Boot catch-up** (NTP only): night 0, school 1/4, cap 4 h world, never below 25; "I napped" if off ≥ 15 min. Heartbeat save keeps last-seen ≤ 5 min stale. **No NTP**: no school/night/catch-up, last-seen 0, nap after 2 h untouched.
- `DEBUG_KEYS` (`PLATFORMIO_BUILD_FLAGS=-DDEBUG_KEYS bun upload`): `F` +1 h, `D`/`N` force day/night, `S` force school, `b` tuck in, `K` 8 h catch-up, `x` snack, `m` medicine, `H` call home, `i` state, `L` language, `e` cycle a forced emotion (rig expressions), `a` hide/show the pet (away), `g` +1 life day (stages and parties; `[life] DEBUG: +1 day`), `E` reset life (panda = egg, others unstarted) and restart, `W` egg warmth 99 (hatches next step), `u` egg +25 warmth (cracks at 33/66/90), `w` 10 s synthetic finger sweep, `[rig]` frame-time line every 3 s (+ the pet's own draw ms, `[rig] head anchor` 1/s, `[rig] idle <pose>`). `-DDEBUG_OFFLINE` skips WiFi (nap after 20 s). `-DLIFE_DEMO` makes a life day last 3 minutes (the calendar is ignored; baby -> grown-up in about 20 minutes).

## Invariants / gotchas (these bite — don't relearn them)

- **Nothing species-specific outside the `Species` descriptor** (paths, geometry, anchors, palette, props, food).
- **Every animal defines its OWN food + biome** (project rule — no drawn-apple fallback, no borrowed world). A missing food sprite safely no-ops (`sprite::decode` fails → buffer released → nothing drawn), so the descriptor can ship before the art.
- **The per-species food cache keys on the `FoodItem*`, not the sprite name** (`engine.cpp` `s_foodItem`). Two species can both name their sprite `"food"`; identical string literals pool to one pointer across files, so keying on the name shows the *previous* species' food after a swap. Don't "simplify" it back to the name.
- **Picker icons are fixed 64×64** — `sprite::decodeOpaque` copies each line at the PNG's native width (no scaling), so tiles can't shrink below 64px wide. The picker is built on `lv_layer_top()` when opened and deleted when closed (~11 KB only while up); the scene (`ui::sceneRoot()`) is hidden while it's open. Icons are decoded as opaque RGB565 (key → tile colour) into the pose-buffer arena (8 KB each, ≤ 8 per page, pagination via "more"); on close the pose is re-decoded (`sprite::reload`). Layout is LVGL flex (4-column row-wrap grid), centred by the flex container.
- **Magenta `0xF81F` is the transparency key in the PNGs**, never inside a silhouette — but it is consumed at **decode time only** (`render/sprite.cpp`: the first pixel = the key → alpha 0 in an RGB565A8 buffer). After decode it's real alpha; nothing at render time knows about magenta. Keep `prep_sprite.py MAGENTA_RGB` in lockstep.
- **Sprites downscale with LANCZOS at `PX=1` (full-res), then re-harden alpha to 1-bit** (`prep_sprite.py _downscale`). NEAREST *dropped* thin features — dream shapes were unrecognizable blobs. Output is **adaptive palette-64 PNG** (`save_sprite`, `dither=NONE`) so full-res fits flash (~40%); PNGdec decodes indexed PNGs on-device. Don't revert to NEAREST, and don't enable dithering (it scatters the magenta key into the art).
- **One pose writer per frame**, priority `kick > tic > emotion` (the pet is hidden while not Home), and **every pose write goes through `pet_view`** — nothing else calls `sprite::decode*` for the pet (only the ball, food, dreams and picker icons decode elsewhere). Foreground effects (`anim::buildForeground` pool) are separate LVGL objects in front of the pet and never touch the pose buffer.
- **`Species::parts` selects the renderer**: non-null → the rig draws the animal; null → whole-pose sprites. Only the panda has parts so far. Away (school/grandma) = `pet_view::setVisible(false)` (hides the sprite image or the rig), never a pose.
- **The pose buffer doubles as the rig's parts arena** (no new heap): for a parts species `PetRig::attach` copies the RAM-tier parts into `s_pose.data` (largest first, 4-byte aligned, ~8 ms); flash-tier parts draw from the `const` data. Never decode a pose PNG while a parts species is active (it scribbles the arena). Anything that borrows the buffer (the picker's icons) must end with `pet_view::restoreAfterArena()` (re-copies the arena / `sprite::reload`). A swap detaches the rig *before* any sprite decode.
- **Rig rendering rules (no PSRAM)**: never set opacity / transform / scale styles on the rig container or a parent (full-area layer malloc); scale only per `lv_image`; whole-pixel moves at scale 256.
- **Animations attach to `pet_view::anchors()`** (live rig head/mouth for a parts species, the descriptor's fixed anchors otherwise), and tell the rig what to watch / when to chomp with per-frame cues (`pet_view::lookAt`, `mouthCue`), cleared after each `pet_view::tick()`. `petHeadAnchor(x, y, halfW)` is the public head anchor (false for sprite species / hidden). Idle frames and kicks map to rig motions (`PetRig::playIdle`, `setBody`); `showEmotion` resets both.
- **Every invalidated area costs a full scene pass**, whatever its size (measured: six tiny sleep-Z areas a frame cost ~20 ms). Several small movers changing every frame are expensive: group them in one object and invalidate only on whole-pixel changes (the sleep Z's: one box, 10 fps steps, 48 → 26 ms frames).
- **No direct panel draws.** Only the LVGL flush in `render/display.cpp` touches the TFT; everything else is an LVGL object or a custom-draw callback.
- **Objects are created once at boot** and only shown/hidden/moved (`draw::obj`, `draw::show`); never create per frame. The picker is the one exception (built on open).
- **After rewriting a sprite buffer call `lv_image_cache_drop` + re-set the src** — `sprite::decode` does it; don't bypass it.
- **Custom draw callbacks must cull every primitive against the clip area** — LVGL calls them once per invalidated area per 24-row chunk; the `draw::` helpers (`render/draw.h`) cull for you. (Spike: unculled 185 ms → culled 45 ms busy frame.) Keep procedural art cheap.
- **Heap is tight (no PSRAM): no per-frame or per-animation big mallocs.** The daydream borrows the kick-ball buffer (`anim::setDreamScratch`) because a 12 KB malloc per daydream fragmented the heap until LVGL's draw-time malloc asserted. An LVGL assert logs `[lv-assert]` and restarts (`lvAssertHook`).
- **Pose buffer is RGB565A8 (3 B/px)**, allocated FIRST at boot at max species size (`sprite::alloc`), never realloc'd. **WiFi/NTP (`syncTime`) runs BEFORE LVGL init** — the WiFi driver needs the heap; built after LVGL's objects it failed to init.
- **Effects allocate nothing at runtime; no layered opa/scale on composite widgets** (`src/ui/fx`, `decor`): every object is created once at boot and only moved/shown/hidden, motion comes from the loop clock (no `lv_anim`), and opacity/scale on a widget with children makes LVGL allocate a draw layer (heap spike). Controls take colours/fonts only from `theme`.
- **One versioned NVS slot per feature.** Care is `"pet"` (v2), life is `"life"` (v1). Life versions migrate records forward, never reset them; neither blob touches the other. Registry slots are **append-only** (both blobs index by slot). A pet's **stage is monotonic**: `life::refresh` only ever raises it, so a wrong clock can't shrink her pet.
- **Display on HSPI, touch on VSPI** (separate buses); upright only (`setRotation(1)`).
- Species swap is **latched, applied only at the top of `loop()`** (atomic; no frame straddles two species). Pose buffer is allocated once at the max species size — never realloc on swap.

## Setup mode (first-time-setup)

- Boot gate in `main.cpp` `setup()`: no completed settings (NVS namespace `"setup"`, key `"cfg"`, `src/io/settings.*`) or a settings request -> `src/setup/setup_mode.cpp` (AP + captive portal + gzipped bilingual page `src/setup/portal.html`, Wi-Fi check, Later), which never builds the pet and always leaves by restart.
- **Wi-Fi only in setup mode or the one-shot at boot** (`syncTime`, with the stored network). Settings come back via the picker's gear (3 s hold) or BOOT (3 s release).
- **Factory reset** = `settings::factoryReset()` (`nvs_flash_erase()` + restart): BOOT 10 s -> erase screen -> hold 3 s, or the page's reset form (type WISSEN/ERASE). Wipes settings and every pet key.
- `.env` is only a developer seed (`SEED_*`, `SETUP_SKIP=1`); `[env:gift]` injects nothing. **Gifting: `bun erase` then `bun upload:gift`.** NVS is unencrypted. Never hold BOOT while switching on (download mode).
- Debug keys (`-DDEBUG_KEYS`, `PLATFORMIO_BUILD_FLAGS=-DDEBUG_KEYS bun upload`) are listed in the glow-up overnight log; `X` forgets the settings (re-seed on a dev build) and never leave a board with `complete=0`.

- **The growing-up party waits for home + awake + touch**: `stage > celebrated` alone never plays it. Until it plays the rig stays at the `celebrated` stage's size and the gift is not worn; needs already follow the real `stage`. The commit (`celebrated`, gift bits for every skipped stage, save) happens at the gift pop, so a power cut mid-party replays it. The worn gift is the highest `gifts` bit (`life::wornGift`); `ui/gift.cpp` draws it procedurally (no art) at `petHeadAnchor`.

## Testing

- `bun native` — 60 Unity tests over `pet` + `sky` + `care` + `text` (hardware-free; the automated safety net). Keep core hardware-free.
- render/anim/main are hardware-bound → verify on-device (Elliot flashes + watches; serial traces `[daynight]`/`[care]`/`[save]`/`[swap]`/`[heap]`/`[png]`). Behavior-neutral A/B baseline: `_bmad-output/implementation-artifacts/epic1-baseline.md`.

## State (2026-12-03)

Swappable-animals refactor **complete**, all 5 epics on `main`. Four species shipping:
giraffe, groundhog, **flamingo** ("frances", lagoon), **cheetah** ("spot", plains) — both added
this session (descriptor + own biome + own food), committed + pushed (`ff006ee`). Also this
session: food-cache swap bug fixed (key on `FoodItem*`), `cleanart` re-run crash fixed (pads
frames to a common size), picker relaid-out (4-across, small title, adaptive back-bar + vertical
centering), and **`docs/adding-an-animal-agent.md`** added — the AI-agent playbook for adding
animals (ask the human for the name; every animal defines its own food + biome). `sleepy` is the
night-sleep pose (draw eyes-closed; prompt now specs a sleep mask + hat). All in the working tree
is committed; next step is an on-device `bun flash` to verify the two new animals + picker + food.

Since then: **duck** ("waddles", marsh, `440a954`) and **panda** (bamboo grove, `6608a34`) added —
six species now. The panda is the **default species** (`registry.cpp` `s_active = &PANDA`) and
was renamed "mochi" → **"oreo"** (`0dca156`, flashed). `displayName`s stay lowercase per the
playbook.

**LVGL migration** done: merged to `main` (`2790dfe`) and the OpenSpec change archived
(`openspec/changes/archive/2026-12-03-migrate-render-to-lvgl/`). The custom compositor + direct
TFT_eSPI drawing are replaced by LVGL 9.6 (scene = object tree, RGB565A8 sprites, LVGL touch
indev, flipped build + OTA slot removed). Its specs are now the main specs:
`openspec/specs/scene-rendering/` and `openspec/specs/touch-controls/`.

## Working style

Elliot: work story-by-story, commit per story, verify on the physical device, often edits art
in parallel. Direct + momentum. Commit/push only when asked. End commit messages with the
`Co-Authored-By` trailer.
