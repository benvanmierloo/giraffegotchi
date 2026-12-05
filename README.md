# ImagiGotchi

<a href="https://www.buymeacoffee.com/benvanmierloo"><img src="https://img.shields.io/badge/Buy%20me%20a%20coffee-ffdd00?logo=buymeacoffee&logoColor=black" alt="Buy me a coffee"></a>

<p>
<img src="docs/screens/home.png" width="32%" alt="Oreo the panda at home">
<img src="docs/screens/picker.png" width="32%" alt="The animal picker">
<img src="docs/screens/play_menu.png" width="32%" alt="The play menu">
</p>

A Tamagotchi-style digital pet on an ESP32 **"Cheap Yellow Display" (CYD)**. You hatch it from an egg, give it a name and look after it on a 240×320 touchscreen. It grows up over about a week, plays games with you, goes to school while you do, and **never dies**.

It is a **swappable-animal platform**: each animal is one data descriptor plus a part set, with its own biome, food, snack and egg, and you switch between them on the device. Six animals ship: a **panda** ("oreo", bamboo grove, the default), a **giraffe** (savanna), a **groundhog** (meadow), a **flamingo** ("frances", lagoon), a **cheetah** ("spot", plains) and a **duck** ("waddles", marsh).

It was built as a gift for a Dutch/Belgian-speaking 9-year-old, so every word on screen exists in Dutch (default) and English, and grown-ups set it up from a phone.

> **A fork.** This project is by [benvanmierloo](https://github.com/benvanmierloo), forked from Elliot Boney's original [elliotboney/giraffegotchi](https://github.com/elliotboney/giraffegotchi). Elliot made the original game, the first swappable-animal design and the art of the giraffe, groundhog, flamingo, cheetah and duck with their biomes and the day/night sky. See [What's new in this fork](#whats-new-in-this-fork).

## What's new in this fork

Forked at `440a954` (the duck), about 140 commits ago. In short: a new renderer, a new way of drawing the pets, and a pet that is kind to a child.

| Upstream | This fork |
|---|---|
| Sprites in LittleFS (`bun uploadfs`), one PNG per pose | **Pet rig**: each animal is drawn from parts (body, head, eyes, mouths, extras), compiled into the firmware. Eyes follow your finger, it blinks and breathes, the mouth opens when touched, one expression per emotion. One `bun upload`, no filesystem |
| Direct TFT drawing | **LVGL 9.6** renderer, with a frame-time pass that keeps busy scenes smooth |
| The pet can "die" (a fast-tap prank) | **Kind care rules**: it never dies and never punishes. Sick → medicine or two care actions; a day sick → it stays at grandma's until you bring it HOME |
| Needs drain ~1 pt/min, all day | A **world clock**: needs last ~8 h awake, pause at night, run at 1/4 speed at school (the pet goes to school too), and catch up fairly after power-off |
| WiFi and location in `.env` | **Setup mode**: a captive portal on a phone for WiFi, the child's name and birthday, language, city, school hours, bedtime and holidays. Factory reset from BOOT |
| Five round buttons | **Candy UI**: Fredoka fonts, pastel buttons, heart meters, particles, banners, seasons, special days and a birthday greeting |
| Pets start grown | **Hatch and grow**: warm the egg, name the baby, and it grows up over about a week with a party and a gift at each stage |
| Rotating mini-games | **Play**: cuddle, tap to hop, a sponge bath, bedtime with a blanket and lamp, a play menu with **Catch** and **Memory**, and tricks the pet learns |
| Five animals, English only | Six animals (the **panda** is new and the default), each with its **own** meal and snack; **Dutch and English** |
| Develop on the board | A **Mac desktop simulator** of the rig and UI for headless screenshots |

Also: upright screen only (no flipped build), espressif32 9.x (Arduino core 4), the `max_app_4MB` partition table, and the specs of record in [`openspec/`](openspec/).

## Screens

Rendered by the desktop simulator (`bun run sim`). Some screens are in Dutch, the default language.

<table>
<tr>
<td align="center"><img src="docs/screens/egg.png" width="240"><br>Warm the egg</td>
<td align="center"><img src="docs/screens/namepad.png" width="240"><br>Name the baby</td>
<td align="center"><img src="docs/screens/gift.png" width="240"><br>Grown up, with a gift</td>
</tr>
<tr>
<td align="center"><img src="docs/screens/bath.png" width="240"><br>Sponge bath</td>
<td align="center"><img src="docs/screens/bedtime.png" width="240"><br>Bedtime</td>
<td align="center"><img src="docs/screens/sick.png" width="240"><br>Sick (never dead)</td>
</tr>
<tr>
<td align="center"><img src="docs/screens/catch.png" width="240"><br>Catch</td>
<td align="center"><img src="docs/screens/memory.png" width="240"><br>Memory</td>
<td align="center"><img src="docs/screens/birthday.png" width="240"><br>The child's birthday</td>
</tr>
<tr>
<td align="center"><img src="docs/screens/sp_giraffe.png" width="240"><br>giraffe</td>
<td align="center"><img src="docs/screens/sp_duck.png" width="240"><br>duck</td>
<td align="center"><img src="docs/screens/sp_flamingo.png" width="240"><br>flamingo</td>
</tr>
<tr>
<td align="center"><img src="docs/screens/sp_cheetah.png" width="240"><br>cheetah</td>
<td align="center"><img src="docs/screens/sp_groundhog.png" width="240"><br>groundhog</td>
<td></td>
</tr>
</table>

## What it does

### Care
- **Four meters** as hearts in the top bar: Hunger, Thirst, Fun, Hygiene. Needs empty in about 8 hours awake. Poop appears about every 70 minutes and costs Hygiene.
- **Buttons:** FEED (the animal's meal), DRINK (a glass with a straw), PLAY, CLEAN, a context button and BOOK (read). The context button is HOME when the pet is away, MEDS when sick, BED at night, otherwise SNACK (the animal's own treat).
- **It never dies and never punishes.** Two hours at Hunger or Hygiene 0 makes it sick; medicine or two care actions make it better. After a day sick it goes to grandma's; HOME brings it back with every need at 50 or more.
- **A world clock:** needs pause at night (20:00-07:00 by default) and at grandma's, and run at 1/4 speed at school (Mon-Fri 08:30-15:30; the pet is away). BED tucks it in and dims the screen; skip bedtime and it wakes a little grumpy (a mood only).
- **Boot catch-up:** after being off, the pet catches up fairly (night skipped, school slowed, capped at 4 hours, never below 25) and says "I napped" if it was off a while.
- **11 emotions** (happy, hungry, thirsty, bored, dirty, sad, sick, sleepy, excited, reading, grumpy), each an expression on the rig.

### Hatching, growing up, parties and gifts
- The panda starts as an **egg**: touch it to keep it warm until it cracks and hatches, then the child **names** it on a keypad. Each other animal starts as an egg the first time it is picked.
- It **grows up over about a week** of real days (baby, kid, teen, grown-up), with a party and a **gift** at each stage: a bow, a star clip, then a tiara, sweatband, nightcap or chef hat depending on how it was cared for.

### Play
- **Cuddle:** rub the pet for hearts and Fun; a short tap makes it hop.
- **Bath:** CLEAN starts a sponge bath; scrub until the bar is full.
- **PLAY opens a menu:** **Catch** (steer the pet to catch its falling food in a 15 s round), **Memory** (a matching game) and **Quick play** (butterfly, bubbles and moves such as the kick ball and kite).
- **Tricks:** play points teach the pet a flip and a dance.
- No coins, shops or currency. The games are just for fun.

### Many animals
- **Hold BOOK** (~0.8 s) to open the picker and tap a face to swap.
- **Each animal is its own world:** parts, animations, biome (sky palette, ground, grass, trees, critters), meal, snack and daydreams change with it, and each keeps its **own** care, life and play state.
- **Everything is saved** in NVS and survives power loss.

### Sky and world
- One **WiFi + NTP** time sync at boot, then WiFi is off. **Sunrise and sunset** are computed on the device from your location (NOAA almanac).
- **Eight sky phases**, a palette per biome, sun and moon arcs, stars and fireflies at night. Seasons, special days and the child's birthday add decor.
- Idle tics (blink, ears, tail), happy daydreams, clouds, birds and butterflies. The backlight dims after 5 minutes idle.
- Without a network there are no school, night or catch-up rules, and the pet naps after 2 hours untouched.

### Setup mode (grown-ups)
- The first boot opens **setup mode**: the board becomes a WiFi access point (`ImagiGotchi-XXXX`) and shows QR codes to join it and open a bilingual page. There you set the home WiFi, the child's name and birthday, language, city and time zone, school days and hours, bedtime and school holidays.
- Back to setup later: hold the picker's gear for 3 s, or hold BOOT for 3 s.
- **Factory reset:** hold BOOT 10 s, or use the page's reset form. It erases every setting and every pet.

## Coming next

Proposed in [`openspec/changes/`](openspec/changes/), not built yet:
- **power-saving**: doze, dim and light sleep when nobody is looking, timed wakes, and a nightly quiet time sync, so the pet can run from a battery.
- **books-tricks-wishes** (from play-test feedback): books teach five new tricks, and the daydream bubble becomes a wish that shows what the pet needs.
- **grove-and-rooms**: on hold.

## Hardware

- **[ESP32-2432S028R "Cheap Yellow Display" (CYD)](https://amzn.to/4vJQgwv)**: ILI9341 240×320 TFT with resistive XPT2046 touch. Display, touch, USB and power are on the board, so that's the whole BOM.

## Getting started

Requires [PlatformIO](https://platformio.org/) (`pio`) and [bun](https://bun.sh). The art pipeline also needs Python 3.12 (`bun setup`).

```sh
bun compile        # build
bun upload         # flash firmware and all art (everything is compiled in)
bun monitor        # serial
```

A board is configured on the device in **setup mode**; nothing is baked into the firmware. For development, a gitignored `.env` seeds the settings (`tools/load_env.py` turns it into `SEED_*` build flags):

```ini
WIFI_SSID="Your Network"
WIFI_PW="your-password"
LAT=30.0858                  # latitude
LON=-97.8403                 # longitude
TZ=CST6CDT,M3.2.0,M11.1.0    # POSIX timezone (handles DST)
SETUP_SKIP=1                 # write the seed as complete settings when the board has none
```

Optional: `CHILD_NAME`, `BIRTHDAY=YYYY-MM-DD`, `LANG=nl|en`. Without `.env` the dev build opens setup mode on first boot.

**Gifting a board:** `bun erase`, then `bun upload:gift` (no `.env` values; the board starts in first-time setup). Never hold BOOT while switching on (that's download mode).

## Dev commands

| Command | What |
|---|---|
| `bun run help` | list these commands |
| `bun setup` | one-time: create `.venv` + install Pillow + numpy (art pipeline) |
| `bun compile` | build firmware |
| `bun upload` | flash firmware **and all art** |
| `bun upload:gift` | the gift build (no `.env`; `bun erase` first) |
| `bun erase` | wipe the whole flash, NVS included |
| `bun native` | run the unit tests (host-native, no board) |
| `bun monitor` | serial monitor |
| `bun run serial:capture -- --seconds N` | time-bounded serial capture |
| `bun run fonts` / `bun run icons` | regenerate the Fredoka fonts / the UI icons |
| `bun run cleanart <name>` | clean raw art in `img/<name>/` (bg-remove + align frames) |
| `bun run cleanart:revert <name>` | restore originals from `img/<name>/.backups/` |
| `bun run cutparts <name>` | cut an animal's poses and props into compiled-in art; `all` prints the flash total |
| `bun run sim` / `bun run sim:shots [name]` | desktop simulator / headless look-check PNGs (`brew install cmake sdl2`) |

Raw equivalents are `pio run -e esp32dev -t <target>`. Debug builds: `PLATFORMIO_BUILD_FLAGS=-DDEBUG_KEYS bun upload` enables serial keys (skip an hour, force night or school, hatch the egg, +1 life day, and more; listed in `CLAUDE.md`).

**Partitions:** `max_app_4MB.csv` (3.875 MB app, no filesystem, no OTA), built at `-O2` for LVGL's software rendering. NVS keeps its offset, so saves survive a partition change.

## Art pipeline

Animals are pixel art, drawn at runtime from **parts** by the pet rig (`src/rig/`). Two steps: **`cleanart`** preps raw generated art into clean transparent source, then **`cutparts`** cuts it into parts and props compiled into the firmware.

```
raw art ──cleanart──► img/<species>/*.png (clean, transparent) ──cutparts──► src/art/<species>_parts.{c,h}, <species>_props.{c,h}
                                                                  ▲
                                                tools/parts/<species>.toml (the cut config)
```

**`cleanart`** (`tools/clean_art.py`) works in place in `img/<species>/`:
- **Background → transparent.** A border-connected flood fill keys the flat light background (including ChatGPT's fake checkerboard) but stops at the black outline, so light areas inside the animal stay.
- **Frame registration.** Body poses are aligned to a reference by FFT cross-correlation of the silhouettes, so the body doesn't drift between frames.
- **Backups.** Originals go to `img/<species>/.backups/`; `bun run cleanart:revert <species>` restores them.

**`cutparts`** (`tools/cut_parts.py`) aligns the poses to `happy`, cuts them into parts per `tools/parts/<species>.toml` and writes const LVGL images into `src/art/`. It downscales by per-pixel majority vote over one palette per animal, so 1-px outlines and colours stay exact. Props (`food`, `snack`, `beach_ball`, `dreamN`) are fitted to 40 / 32 / 80 / 64 px. It prints the RAM/flash budget, writes previews to `img/<species>/.parts/` and refuses to write if the parts don't fit the 72,000 B arena. Never hand-edit `src/art/`. See the [development guide](docs/development-guide.md#cut-parts-rig-species) and [`docs/part-friendly-art.md`](docs/part-friendly-art.md).

Check the result without a board: `bun run sim:shots <species>` renders every emotion, the gaze, blinks and more (`tools/sim/shots/`).

## Adding an animal

An animal is **data + art**, with no engine changes. Using an AI coding agent? Point it at [`docs/adding-an-animal-agent.md`](docs/adding-an-animal-agent.md). Every animal defines its **own** meal, snack and biome.

<details>
<summary>The full pose set (flamingo)</summary>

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

</details>

To add one, say a flamingo:

1. **Generate art** with [`docs/PET_PROMPT.md`](docs/PET_PROMPT.md): fill its two `{{...}}` slots (animal + look) and paste it into ChatGPT for the poses (`happy`, `happy3`, `hungry`, `sad`, `excited`, `sleepy`, `sick`, `reading`, `thirsty`, `bored`, `dirty`, `blink`, `ears_up`, `tail_left`, plus `kick1`/`kick2` for a kicker; `happy2` and `ears_down` are optional) and the objects (`food`, `snack`, `beach_ball`, optional `dream1..N`; daydreams are happy wishes only). **Every pose on one canvas size**, drawn to the face template in [`docs/part-friendly-art.md`](docs/part-friendly-art.md). Save them in `img/flamingo/` (objects in `img/flamingo/objects/`).
2. **Clean:** `bun run cleanart flamingo`.
3. **Cut config:** copy the `tools/parts/*.toml` with the nearest anatomy (round head: `panda`; long neck: `giraffe`; one blob with a beak: `duck`) to `tools/parts/flamingo.toml` and adjust its boxes.
4. **Cut:** `bun run cutparts flamingo`, check the budget and the previews in `img/flamingo/.parts/`, then `bun run sim:shots flamingo` and look at the PNGs.
5. **Descriptor:** copy `src/species/panda.cpp` to `src/species/flamingo.cpp` and edit the `Species` (name, `displayName`, `geom`, `anchors`, `caps`, `anims`, `biome`, `food`, `snack`, `ball`, `dreams`, `parts`), its `AnimSet` and `Biome` (8-phase palette, grass, stars, fireflies, optional tree hook drawn with the culling `draw::` helpers from `src/render/draw.h`), and add an egg look `EGG_FLAMINGO` in `src/species/egg_looks.h`.
6. **Register:** add `extern const Species FLAMINGO;` and `&FLAMINGO` to `SPECIES[]` in `src/species/registry.cpp` (append only: saves index by slot).
7. **Build + flash:** `bun native && bun upload`. Hold BOOK and the flamingo's egg appears in the picker.

`displayName` is the picker label (the pet's given name, e.g. `"frances"`); `name` is the art folder and save id. Signature moves (kick, kite) are opt-in `Capability` flags.

## Project layout

Layered, one-way dependencies (`main → {render, anim, rig, species, core} → hardware`):

| Path | What's there |
|---|---|
| `src/pet.{h,cpp}` + `src/core/` | Hardware-free logic, unit-tested on `native`: `pet` (meters, emotions, care rules), `sky`, `care` (schedule, catch-up), `life` (stages, egg, naming), `play`, `season`, `setup_rules`, `text` (NL/EN). |
| `src/species/` | The `Species`/`AnimSpec`/`Biome` types, the `registry`, one data file per animal, and the egg looks. |
| `src/anim/` | `engine` (idle tics, foreground effects, food) and `pet_view`, the one seam every pet write goes through. |
| `src/rig/` | The pet rig: parts, breathing, blink, gaze, mouth, expressions, proportions, and the picker face. LVGL + libc only, so the simulator builds it as-is. |
| `src/art/` | **Generated** by `tools/cut_parts.py`: each animal's parts and props as const images in flash. |
| `src/ui.{h,cpp}`, `src/render/` | The LVGL scene (biome sky, ground, trees, grass, sun/moon, critters), the LVGL flush over TFT_eSPI, `DrawCtx` draw helpers. |
| `src/ui/` | The candy chrome and screens: `theme`, `hud`, `actionbar`, `fx`, `decor`, drink glass, egg, name keypad, gift, bath, bedtime, play menu, Catch and Memory. `src/play/` holds the trick keyframes. |
| `src/setup/` | Setup mode: access point, captive portal, the bilingual page. |
| `src/io/` | NVS: `save` (care + active animal, `"pet"`; `"life"`), `play_save` (`"play"`), `settings` (`"setup"`/`"cfg"`). |
| `src/main.cpp` | Orchestration: loop, touch, WiFi/NTP, the active animal and atomic swap, picker, backlight. |
| `test/` | Unity tests over the core and the rig's expression table. |
| `tools/` | `clean_art.py`, `cut_parts.py` + `parts/<sp>.toml`, `pixel_props.py`, `sim/` (desktop simulator), `load_env.py`, font/icon and serial helpers. |

## Docs

- [`docs/architecture.md`](docs/architecture.md): modules, invariants, the swappable-animal design.
- [`docs/development-guide.md`](docs/development-guide.md): build, flash, test, the cut tool, the simulator.
- [`docs/STATUS.md`](docs/STATUS.md): rendering internals and display gotchas.
- [`docs/PET_PROMPT.md`](docs/PET_PROMPT.md): the prompt for a new animal's poses.
- [`docs/part-friendly-art.md`](docs/part-friendly-art.md): how to draw an animal so it cuts cleanly.
- [`docs/adding-an-animal-agent.md`](docs/adding-an-animal-agent.md): the playbook for an AI agent.
- [`openspec/specs/`](openspec/specs/): the specs of record (care rules, setup, rig, life stages, play, theme, ...). Archived changes are in `openspec/changes/archive/`.

## Credits and support

ImagiGotchi is by [Ben Van Mierloo](https://github.com/benvanmierloo).

It started as a fork of Elliot Boney's original [Giraffegotchi](https://github.com/elliotboney/giraffegotchi) (up to commit `440a954`). Elliot made the original game, the first swappable-animal design and the art of the giraffe, groundhog, flamingo, cheetah and duck with their biomes and the day/night sky. Thank you, Elliot! The rest is by Ben, including the panda, the pet rig, the LVGL renderer, the care rules, setup mode, the candy UI, hatching and growing up, play and games, and power saving. See `LICENSE`.

If you enjoy it, you can [buy me a coffee](https://www.buymeacoffee.com/benvanmierloo).
