# Giraffegotchi

<img width="523" height="388" alt="image" src="https://github.com/user-attachments/assets/f9c86c1c-1b28-4a17-929a-1d7cde17333a" />

A Tamagotchi-style digital pet running on an ESP32 **"Cheap Yellow Display" (CYD)**. It began as a giraffe and is now a **swappable-animal platform**: each animal is one *data descriptor* plus a set of art parts — its own animations, biome, and food — and you switch between them right on the device. Ships with six: a **giraffe** (savanna), a **groundhog** (meadow), a **flamingo** ("frances", lagoon), a **cheetah** ("spot", plains), a **duck** ("waddles", marsh), and a **panda** ("oreo", bamboo grove — the default). Feed, water, play, and clean up on a 240×320 touchscreen, in a hand-drawn world that follows the real sun.

## What it does

Tap the round buttons to look after your pet. Its mood is driven by four care meters, and its world follows the real time and the location you set: sunrise, sunset and the day/night cycle are computed on-device. It is built as a gift for a Dutch/Belgian-speaking child, so every word on screen exists in Dutch (default) and English.

### Care model (kind care rules)
- **Four meters** (shown as hearts in the top bar): Hunger, Thirst, Fun, Hygiene. Needs empty in about 8 hours awake; poop appears about every 70 minutes and costs Hygiene.
- **Actions:** FEED, DRINK, PLAY, CLEAN, a context button (SNACK, MEDS when sick, BED at night, HOME when the pet is away) and BOOK (read).
- **The pet never dies and never punishes.** If it stays at Hunger/Hygiene 0 it gets sick, and medicine or two care actions make it better. After a day sick it goes to grandma's; HOME brings it back with every need at 50 or more.
- **A world clock:** needs pause at night (20:00-07:00 by default) and at grandma's, and run at 1/4 speed at school (Mon-Fri 08:30-15:30; the pet is away). Bedtime: BED tucks the pet in and dims the screen; skip it and the pet wakes a little grumpy (a mood only).
- **Boot catch-up:** after being switched off the pet catches up fairly (night skipped, school slowed, capped at 4 hours, never below 25) and says "I napped" if it was off a while.
- **11 emotions** (happy, hungry, thirsty, bored, dirty, sad, sick, sleepy, excited, reading, grumpy), each drawn by the pet rig: eyes that follow your finger, a mouth that opens when you touch it.

### Setup mode (grown-ups)
- First boot (or the picker's gear held 3 s, or BOOT held 3 s) opens **setup mode**: the board becomes a Wi-Fi access point with a captive portal and a bilingual page for the home Wi-Fi, the child's name and birthday, language, sky city and time zone, school days/hours, bedtime and school holidays. Wi-Fi is used only there and for one time sync at boot.
- A factory reset (BOOT held 10 s, or the page's reset form) erases every setting and pet.

### The pet rig, for all six animals
Every animal is drawn from separate parts (body, head, eyes, mouths, extras) cut from its art and compiled in, with breathing, blinking, eye-follow, an expression per emotion and baby-to-grown-up proportions.

### Candy UI
A shared look (Fredoka fonts, pastel round buttons, heart meters, particle effects, a picture bubble and celebration banners) that flips with day and night. Seasons, special days and the child's birthday add decor and a greeting.

### Hatching, growing up, parties and gifts
- The default panda starts as an **egg**: keep it warm by touch and it cracks and hatches; the child **names** it on a keypad. Each other animal starts as an egg the first time it is picked.
- It **grows up over about a week** (baby, kid, teen, grown-up) from real calendar days, with a party and a **gift** accessory at each stage (bow, star clip, then a tiara, sweatband, nightcap or chef hat depending on how it was cared for).

### Play
- **Cuddle:** rubbing the pet shows hearts and fills Fun; a short tap makes it hop.
- **Bath:** CLEAN starts a sponge bath; scrub the pet until the bar is full.
- **Bedtime:** the BED button tucks the pet in.
- **PLAY opens a menu:** **Catch**, **Memory**, and **Quick play** (butterfly, bubbles and per-animal moves such as the kick ball and kite).
- **Tricks:** play points teach the pet a flip and a dance.
- No coins, shops or currency; games are for fun only.

### Multiple animals
- **Switch on-device:** hold **BOOK** (~0.8 s) to open a full-screen picker, tap an animal's face to swap.
- **Each animal is its own world:** its parts, animation set, **biome** (sky palette, ground, grass, trees, critters) and **food** change with it, and each keeps its **own** care, life and play state.
- **Persistent:** everything survives power loss (NVS); the device boots straight back into the pet.

### Day/night cycle (synced to real time + your location)
- One-shot **WiFi + NTP** time sync at boot, then WiFi drops. **Sunrise/sunset** are computed locally from your lat/long (NOAA almanac); no API needed.
- **Eight sky phases**, each biome with its own palette; sun and moon arc overhead, stars and fireflies at night.
- No network: no school, night or catch-up rules, and the pet naps after 2 hours untouched.

### A living world
Idle tics (blink, ears, tail), daydream bubbles, ambient clouds/birds/butterflies/fireflies, and night sleep. The backlight dims after 5 minutes idle.

## Hardware

- **[ESP32-2432S028R "Cheap Yellow Display" (CYD)](https://amzn.to/4vJQgwv)** — ILI9341 240×320 TFT with resistive XPT2046 touch. The board has display, touch, USB, and power built in — that's the whole BOM.

## Configuration

A gifted board is configured on the device itself, in **setup mode** (see above); nothing is baked into the firmware. For development, a gitignored `.env` seeds the settings (read by `tools/load_env.py` into `SEED_*` build flags):

```ini
WIFI_SSID="Your Network"
WIFI_PW="your-password"
LAT=30.0858                  # latitude
LON=-97.8403                 # longitude
TZ=CST6CDT,M3.2.0,M11.1.0    # POSIX timezone (handles DST)
SETUP_SKIP=1                 # write the seed as complete settings when the board has none
```

Optional: `CHILD_NAME`, `BIRTHDAY=YYYY-MM-DD`, `LANG=nl|en`. Without `.env` the dev build opens setup mode on first boot. **Gifting:** `bun erase`, then `bun upload:gift` (no `.env` values injected; the board starts first-time setup).

## Dev commands

Requires [PlatformIO](https://platformio.org/) (`pio`) and, for the art pipeline, [bun](https://bun.sh) + Python 3.12. Common tasks are wrapped as bun scripts (`package.json`):

| Command | What |
|---|---|
| `bun run help` | list these commands |
| `bun setup` | one-time: create `.venv` + install Pillow + numpy (art pipeline) |
| `bun compile` | build firmware |
| `bun upload` | flash firmware **and all art** (everything is compiled in; there is no separate sprite flash) |
| `bun upload:gift` | the gift build (no `.env` credentials; `bun erase` first) |
| `bun erase` | wipe the whole flash, NVS included |
| `bun native` | run the unit tests (host-native, no board; 106) |
| `bun monitor` | serial monitor |
| `bun run serial:capture -- --seconds N` | time-bounded serial capture (see the script's header) |
| `bun run fonts` / `bun run icons` | regenerate the Fredoka fonts / the UI icons (`src/ui/`) |
| `bun run cleanart <name>` | clean raw source art in `img/<name>/` (bg-remove + align frames) |
| `bun run cleanart:revert <name>` | restore originals from `img/<name>/.backups/` |
| `bun run cutparts <name>` | cut a species' poses and props into compiled-in art (`tools/parts/<name>.toml` → `src/art/<name>_{parts,props}.{c,h}`); `all` prints the flash total |
| `bun run sim` / `bun run sim:shots [name]` | desktop simulator / headless look-check PNGs (no board needed) |

Every animal's art is compiled into the firmware, so **`bun upload`** is the only flash step. Raw equivalents are plain `pio run -e esp32dev -t <target>`.

**Partitions / orientation:** the firmware is upright only. It uses the stock `max_app_4MB.csv` table (3.875 MB app, no filesystem, no OTA — the renderer is LVGL 9.6, built at `-O2`). NVS keeps its offset, so saves survive a partition change.

## Art pipeline

Animals are illustrated pixel art, drawn at runtime from **parts** (body, head, eyes, mouths, ears, …) by the pet rig in `src/rig/`. Two stages: **`cleanart`** preps raw generated art into clean transparent source, then **`cutparts`** cuts that source into parts and props that are compiled into the firmware.

```
raw art ──cleanart──► img/<species>/*.png (clean, transparent) ──cutparts──► src/art/<species>_parts.{c,h}, <species>_props.{c,h}
                                                                  ▲
                                                tools/parts/<species>.toml (the cut config)
```

### 1. `cleanart` — prep the raw art (`tools/clean_art.py`)

LLM-generated frames arrive with a background to strip and a few pixels of drift between frames. `bun run cleanart <species>` fixes both, **in place** in `img/<species>/`:

- **Background → true transparent PNG.** A border-connected flood fill keys the flat light background (incl. ChatGPT's fake-transparent white/gray checkerboard) but stops at the hard black outline — so interior pink can't hole through and interior light areas (book pages) stay. Not ML; deterministic.
- **Frame registration.** Body poses are aligned to a reference by the shift that maximizes silhouette overlap (FFT cross-correlation), so the body doesn't drift between frames. `kick*` are background-removed but not nudged; `objects/` are background-removed only.
- **Backups + revert.** Originals go to `img/<species>/.backups/`; `bun run cleanart:revert <species>` restores them.

Tune barriers/margins at the top of `tools/clean_art.py` (`OUTLINE_DARK`, `FLOOD_SAT`, `MARGIN`, `REF_POSE`).

### 2. `cutparts` — cut parts and props (`tools/cut_parts.py`)

`bun run cutparts <species>` reads the poses in `img/<species>/`, aligns them to the `happy` pose, cuts them into parts per `tools/parts/<species>.toml`, and writes const LVGL images and the part table into `src/art/`. Props (`objects/food`, `snack`, `beach_ball`, `dreamN`) are fitted to their device sizes (40 / 32 / 80 / 64 px). It prints each part's size and the RAM/flash budget, writes look-check previews to `img/<species>/.parts/`, and refuses to write if the parts don't fit the 72,000 B arena. Output is deterministic and committed. See the [development guide](docs/development-guide.md#cut-parts-rig-species) for the config, and [`docs/part-friendly-art.md`](docs/part-friendly-art.md) for how to draw art that cuts cleanly.

Check the result without a board: `bun run sim:shots <species>` renders every emotion, the gaze, blinks and more as PNGs (`tools/sim/shots/`).

## Adding an animal

An animal is **data + art** — no engine changes (that's the whole point of the refactor). Using an AI coding agent? Point it at [`docs/adding-an-animal-agent.md`](docs/adding-an-animal-agent.md) — a step-by-step playbook that encodes the invariants and the food+biome rule. The full pose set looks like this (flamingo — click any thumbnail for the full-size image):

<table>
<tr>
<td align="center"><a href="img/flamingo/happy.png"><img src="docs/poses/flamingo/happy.png" width="100" alt="happy"></a><br><code>happy</code></td>
<td align="center"><a href="img/flamingo/happy2.png"><img src="docs/poses/flamingo/happy2.png" width="100" alt="happy2"></a><br><code>happy2</code></td>
<td align="center"><a href="img/flamingo/happy3.png"><img src="docs/poses/flamingo/happy3.png" width="100" alt="happy3"></a><br><code>happy3</code></td>
<td align="center"><a href="img/flamingo/excited.png"><img src="docs/poses/flamingo/excited.png" width="100" alt="excited"></a><br><code>excited</code></td>
<td align="center"><a href="img/flamingo/reading.png"><img src="docs/poses/flamingo/reading.png" width="100" alt="reading"></a><br><code>reading</code></td>
</tr>
<tr>
<td align="center"><a href="img/flamingo/hungry.png"><img src="docs/poses/flamingo/hungry.png" width="100" alt="hungry"></a><br><code>hungry</code></td>
<td align="center"><a href="img/flamingo/thirsty.png"><img src="docs/poses/flamingo/thirsty.png" width="100" alt="thirsty"></a><br><code>thirsty</code></td>
<td align="center"><a href="img/flamingo/sad.png"><img src="docs/poses/flamingo/sad.png" width="100" alt="sad"></a><br><code>sad</code></td>
<td align="center"><a href="img/flamingo/sick.png"><img src="docs/poses/flamingo/sick.png" width="100" alt="sick"></a><br><code>sick</code></td>
<td align="center"><a href="img/flamingo/sleepy.png"><img src="docs/poses/flamingo/sleepy.png" width="100" alt="sleepy"></a><br><code>sleepy</code></td>
</tr>
<tr>
<td align="center"><a href="img/flamingo/bored.png"><img src="docs/poses/flamingo/bored.png" width="100" alt="bored"></a><br><code>bored</code></td>
<td align="center"><a href="img/flamingo/dirty.png"><img src="docs/poses/flamingo/dirty.png" width="100" alt="dirty"></a><br><code>dirty</code></td>
<td align="center"><a href="img/flamingo/blink.png"><img src="docs/poses/flamingo/blink.png" width="100" alt="blink"></a><br><code>blink</code></td>
<td align="center"><a href="img/flamingo/ears_up.png"><img src="docs/poses/flamingo/ears_up.png" width="100" alt="ears_up"></a><br><code>ears_up</code></td>
<td align="center"><a href="img/flamingo/ears_down.png"><img src="docs/poses/flamingo/ears_down.png" width="100" alt="ears_down"></a><br><code>ears_down</code></td>
</tr>
<tr>
<td align="center"><a href="img/flamingo/tail_left.png"><img src="docs/poses/flamingo/tail_left.png" width="100" alt="tail_left"></a><br><code>tail_left</code></td>
<td align="center"><a href="img/flamingo/kick1.png"><img src="docs/poses/flamingo/kick.png" width="100" alt="kick1"></a><br><code>kick1</code></td>
<td align="center"><a href="img/flamingo/kick2.png"><img src="docs/poses/flamingo/kick2.png" width="100" alt="kick2"></a><br><code>kick2</code></td>
</tr>
</table>

To add one, say a flamingo:

1. **Generate art** → use [`docs/PET_PROMPT.md`](docs/PET_PROMPT.md): fill its two `{{...}}` slots (animal + look) and paste it into ChatGPT to produce the poses (`happy`, `happy3`, `hungry`, `sad`, `excited`, `sleepy`, `sick`, `reading`, `thirsty`, `bored`, `dirty`, `blink`, `ears_up`, `tail_left`, plus `kick1`/`kick2` for a kicker; `happy2` and `ears_down` are optional) and the objects (`food`, `snack`, `beach_ball`, optional `dream1..N`). **Every pose on one canvas size**, and draw to the face template in [`docs/part-friendly-art.md`](docs/part-friendly-art.md). Save them into `img/flamingo/` (objects under `img/flamingo/objects/`). There is no `dead` pose and no `icon`: the picker shows the animal's head.
2. **Clean** → `bun run cleanart flamingo` (bg-remove + align frames; originals backed up to `img/flamingo/.backups/`, revert with `bun run cleanart:revert flamingo`).
3. **Cut config** → copy the `tools/parts/*.toml` with the nearest anatomy (round head: `panda`; long neck: `giraffe`; one blob with a beak: `duck`) to `tools/parts/flamingo.toml` and adjust its boxes.
4. **Cut** → `bun run cutparts flamingo` writes `src/art/flamingo_parts.{c,h}` and `flamingo_props.{c,h}`; check the budget it prints and the previews in `img/flamingo/.parts/`, then `bun run sim:shots flamingo` to look at every emotion on the desktop simulator.
5. **Descriptor** → add `src/species/flamingo.cpp`: a `Species` (name, `displayName`, `geom`, `anchors`, `caps`, `anims`, `biome`, `food`, `snack`, `ball`, `dreams`, `parts`) plus its `AnimSet` and a `Biome`, and an egg look (`EGG_<NAME>` in `src/species/egg_looks.h`: base colour, mark colour, pattern). Copy `panda.cpp` and edit the values — geometry `W/H/X/Y`, anchor points, the pose-name frame lists, the 8-phase palette, grass/stars/fireflies, and (optional) tree hook — `void (*)(DrawCtx& dc, int x, int baseY)` drawing with the `draw::` helpers (`fillRect`/`fillCircle`/`fillEllipse`/`fillTriangle`/`line`/`pixel` from `src/render/draw.h`; see `drawAcaciaTree` in `ui.cpp`). They cull against the clip area, but a custom draw still runs per redraw chunk, so keep it cheap.
6. **Register** → add `extern const Species FLAMINGO;` and `&FLAMINGO` to the `SPECIES[]` list in `src/species/registry.cpp`.
7. **Build + flash** → `bun native && bun upload`. Hold BOOK → the flamingo tile appears in the picker.

Notes: `displayName` is the picker label (the pet's given name, e.g. `"frances"`) and is separate from the internal `name` used for the art folder + save id. Signature moves (kick/kite) are opt-in `Capability` flags; a species that omits them just doesn't run that code. The parts arena is a fixed 72,000 B and the cut tool checks that the animal's RAM tier fits, so a bigger animal needs no other change.

## Project layout

Layered, one-way dependencies (`main → {render, anim, rig, species, core} → hardware`):

| Path | What's there |
|---|---|
| `src/pet.{h,cpp}` + `src/core/` | Hardware-free core logic, unit-tested on `native`: `pet` (meters, emotions, care rules), `sky` (solar/phase), `care` (schedule, catch-up), `life` (stages, egg, naming), `play` (touch metering, tricks), `season`, `setup_rules`, `text` (NL/EN). |
| `src/species/` | The `Species`/`AnimSpec`/`Biome` data types (`species.h`), the `registry`, and each animal as a data file (`giraffe.cpp`, `groundhog.cpp`, `flamingo.cpp`, `cheetah.cpp`, `duck.cpp`, `panda.cpp`). |
| `src/anim/` | `engine` — the data-driven animation player (idle tics, foreground composers, per-species food); `pet_view` — the seam to the rig. |
| `src/rig/` | The pet rig: draws an animal from separate parts (eyes that follow the finger, blink, breathing, mouth-on-touch, an expression per emotion), plus the picker face. LVGL + libc only. |
| `src/art/` | **Generated** by `tools/cut_parts.py`: each animal's parts and props as const images in flash. Never edit by hand. |
| `src/ui.{h,cpp}` (render layer) | Pixels: LVGL scene object tree (biome sky/ground/trees/grass, sun/moon, critters), meters/buttons, procedural art. With `src/render/{display,draw}`: LVGL flush over TFT_eSPI, `DrawCtx` draw helpers. |
| `src/ui/` | The candy chrome and screens (LVGL only): `theme`, `hud`, `actionbar`, `fx`, `decor`, egg, name keypad, gift, bath, bedtime, play menu and the Catch/Memory games. `src/play/` holds the trick keyframes. |
| `src/setup/` | Setup mode: access point, captive portal and the bilingual page. |
| `src/io/` | NVS persistence: `save` (care + active species, key `"pet"`, and `"life"`), `play_save` (`"play"`), `settings` (namespace `"setup"`, key `"cfg"`). |
| `src/main.cpp` | Orchestration: `setup`/`loop`, touch, WiFi/NTP, the active-species pointer + atomic swap, backlight. |
| `test/` | Unity tests over the pure core and the rig's expression table (`test_pet`, `test_care`, `test_life`, `test_play`, `test_rig`, ...). |
| `tools/` | `clean_art.py` (raw-art prep), `cut_parts.py` + `parts/<sp>.toml` (cut parts), `sim/` (desktop simulator), `load_env.py` (`.env` → seed flags), UI asset and serial helpers. |
| `img/` → `src/art/` | Per-species source art → generated, compiled-in parts and props. |

## Docs

- [`docs/architecture.md`](docs/architecture.md) — the post-refactor architecture: modules, invariants, and the swappable-species design.
- [`docs/development-guide.md`](docs/development-guide.md) — build/flash/test, the cut tool, the simulator, adding an animal.
- [`docs/STATUS.md`](docs/STATUS.md) — rendering internals, the LVGL object tree, display gotchas.
- [`docs/PET_PROMPT.md`](docs/PET_PROMPT.md) — the ChatGPT prompt for generating a new animal's pose set.
- [`docs/part-friendly-art.md`](docs/part-friendly-art.md) — how to draw an animal so it cuts cleanly into parts.
- [`docs/adding-an-animal-agent.md`](docs/adding-an-animal-agent.md) — the step-by-step playbook for an AI agent.
- `openspec/specs/` — the main specs (care rules, setup, rig, life stages, play, ...); `openspec/runs/2026-12-04-glow-up/overnight-log.md` — the log of the glow-up run (open questions, morning checks).
- `openspec/changes/archive/2026-07-01-swappable-animals/` — the architecture spine (AD-1..15) + the epic/story backlog the refactor was built from.
