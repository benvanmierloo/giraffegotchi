# ImagiGotchi

<a href="https://www.buymeacoffee.com/benvanmierloo"><img src="https://img.shields.io/badge/Buy%20me%20a%20coffee-ffdd00?logo=buymeacoffee&logoColor=black" alt="Buy me a coffee"></a>

<p>
<img src="docs/screens/home.png" width="32%" alt="Oreo the panda at home">
<img src="docs/screens/picker.png" width="32%" alt="The animal picker">
<img src="docs/screens/play_menu.png" width="32%" alt="The play menu">
</p>

A Tamagotchi-style digital pet on an ESP32 **"Cheap Yellow Display" (CYD)**. You hatch it from an egg, give it a name and look after it on a 240×320 touchscreen. It grows up over about a week, plays games with you, goes to school while you do, and **never dies**.

It is a **swappable-animal platform**: each animal is one data descriptor plus a part set, with its own biome, food, snack and egg, and you switch between them on the device. Six animals ship: a **panda** ("oreo", bamboo grove, the default), a **giraffe** (savanna), a **groundhog** (meadow), a **flamingo** ("frances", lagoon), a **cheetah** ("spot", plains) and a **duck** ("waddles", marsh).

Every word on screen is in Dutch (default) and English, and grown-ups set it up from a phone. It started as a fork of Elliot Boney's [Giraffegotchi](https://github.com/elliotboney/giraffegotchi) ([what changed](#fork-and-credits)).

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

**Care.** Four heart meters (Hunger, Thirst, Fun, Hygiene) empty in about 8 hours awake, and poop appears about every 70 minutes. The buttons are FEED (the animal's meal), DRINK, PLAY, CLEAN, BOOK and a context button: HOME when the pet is away, MEDS when sick, BED at night, otherwise SNACK (the animal's own treat). Eleven emotions, each an expression on the pet.

**It never dies and never punishes.** Two hours at Hunger or Hygiene 0 makes it sick; medicine or two care actions make it better. After a day sick it stays at grandma's until you tap HOME, and it comes back with every need at 50 or more.

**A world clock.** Needs pause at night (20:00-07:00 by default) and at grandma's, and run at 1/4 speed at school (Mon-Fri 08:30-15:30; the pet goes too). BED tucks it in; if bedtime is skipped it wakes a little grumpy (mood only). After being switched off it catches up fairly (night skipped, school slowed, at most 4 hours, never below 25) and says "I napped".

**Growing up.** The panda starts as an **egg**: touch it to keep it warm until it hatches, then the child **names** it. Each other animal starts as an egg the first time it is picked. Over about a week it grows from baby to grown-up, with a party and a **gift** at each stage (a bow, a star clip, then a tiara, sweatband, nightcap or chef hat, depending on how it was cared for).

**Play.** Rub the pet to cuddle it, tap it to make it hop, scrub it in a sponge bath. PLAY opens a menu with **Catch** (steer the pet to catch falling food), **Memory** (a matching game) and **Quick play**. Play points teach it a flip and a dance, and reading books together teaches five more tricks (wink, bow, peekaboo, wiggle, a big jump). Its thought bubble shows what it wishes for (food, a drink, play, a bath, medicine), else a happy daydream. There are no coins, shops or currency.

**Many animals.** Hold BOOK (~0.8 s) to open the picker and tap a face. Each animal has its own parts, biome, meal, snack and daydreams, and keeps its own care, life and play state. Everything is saved and survives power loss.

**Sky and world.** One WiFi + NTP time sync at boot, then WiFi goes off. Sunrise and sunset are computed on the device from your location; eight sky phases per biome, sun and moon, stars and fireflies, seasons, special days and the child's birthday. Without a network there are no school, night or catch-up rules.

**Power saving.** When nobody touches it, the screen dims after about 3 minutes and goes dark a minute later (light sleep, no reboot); a tap or BOOT wakes it at once. Dark is not off: the pet's day goes on under the normal rules, and the screen lights up by itself at wake time, bedtime and the end of school. Once a night it restarts quietly with the screen dark to correct the clock.

**Setup mode (grown-ups).** The first boot turns the board into a WiFi access point (`ImagiGotchi-XXXX`) with QR codes for a bilingual setup page: home WiFi, the child's name and birthday, language, city, school days and hours, bedtime and holidays. Back to setup later: hold the picker's gear or BOOT for 3 s. **Factory reset:** hold BOOT 10 s, or use the page's reset form.

## Getting started

Hardware: an **[ESP32-2432S028R "Cheap Yellow Display"](https://amzn.to/4vJQgwv)** (ILI9341 240×320 TFT, XPT2046 touch). Display, touch, USB and power are on the board, so that's the whole BOM.

Software: [PlatformIO](https://platformio.org/) (`pio`) and [bun](https://bun.sh); the art pipeline also needs Python 3.12.

| Command | What |
|---|---|
| `bun compile` / `bun upload` | build / flash firmware **and all art** (everything is compiled in, no filesystem) |
| `bun monitor` | serial monitor (`bun run serial:capture -- --seconds N` for a timed capture) |
| `bun native` | unit tests on the host, no board |
| `bun erase` / `bun upload:gift` | wipe the flash / the gift build |
| `bun run sim` / `bun run sim:shots [name]` | desktop simulator / headless screenshots (`brew install cmake sdl2`) |
| `bun setup` | one-time Python setup for the art pipeline |
| `bun run cleanart <name>` / `cutparts <name>` | the art pipeline (below) |
| `bun run fonts` / `bun run icons` | regenerate fonts / icons |
| `bun run help` | list every command |

A board is configured on the device in setup mode; nothing is baked in. For development, a gitignored `.env` seeds the settings:

```ini
WIFI_SSID="Your Network"
WIFI_PW="your-password"
LAT=30.0858
LON=-97.8403
TZ=CST6CDT,M3.2.0,M11.1.0    # POSIX timezone
SETUP_SKIP=1                 # skip setup mode on a board with no settings
# optional: CHILD_NAME, BIRTHDAY=YYYY-MM-DD, LANG=nl|en
```

**Gifting a board:** `bun erase`, then `bun upload:gift` (no `.env`; it starts in setup mode). Never hold BOOT while switching on (that's download mode).

**Debug builds:** `PLATFORMIO_BUILD_FLAGS=-DDEBUG_KEYS bun upload` adds serial keys (skip an hour, force night or school, hatch the egg, +1 life day, next power stage, ...; listed in `CLAUDE.md`). Add `-DPOWER_NO_SLEEP` for long serial sessions: serial input cannot wake a dark board.

## Art pipeline

Animals are pixel art, drawn at runtime from **parts** by the pet rig (`src/rig/`):

```
raw art ──cleanart──► img/<species>/*.png ──cutparts──► src/art/<species>_{parts,props}.{c,h}
                                             ▲
                          tools/parts/<species>.toml (the cut config)
```

- **`cleanart`** makes the background transparent (stopping at the black outline) and aligns the poses so the body doesn't drift. Originals go to `img/<species>/.backups/` (`bun run cleanart:revert <species>`).
- **`cutparts`** cuts the poses into parts and props as const LVGL images in flash. It downscales by majority vote over one palette per animal, so 1-px outlines and colours stay exact, and refuses to write if the parts don't fit the 72,000 B RAM arena. Never hand-edit `src/art/`.
- **Check without a board:** `bun run sim:shots <species>` renders every emotion, gaze and blink to `tools/sim/shots/`.

Details: the [development guide](docs/development-guide.md#cut-parts-rig-species) and [`docs/part-friendly-art.md`](docs/part-friendly-art.md).

## Adding an animal

An animal is **data + art**, with no engine changes, and it defines its **own** meal, snack and biome. Using an AI coding agent? Point it at [`docs/adding-an-animal-agent.md`](docs/adding-an-animal-agent.md).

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

1. **Generate art** with [`docs/PET_PROMPT.md`](docs/PET_PROMPT.md): fill its two `{{...}}` slots and generate the poses above (`happy2` and `ears_down` are optional; `kick1`/`kick2` only for a kicker) and the objects (`food`, `snack`, `beach_ball`, optional `dream1..N`, happy wishes only). Every pose on one canvas size, drawn to the face template in [`docs/part-friendly-art.md`](docs/part-friendly-art.md). Save them in `img/flamingo/` (objects in `img/flamingo/objects/`).
2. **Clean:** `bun run cleanart flamingo`.
3. **Cut config:** copy the `tools/parts/*.toml` with the nearest anatomy (round head: `panda`; long neck: `giraffe`; one blob with a beak: `duck`) to `tools/parts/flamingo.toml` and adjust its boxes.
4. **Cut:** `bun run cutparts flamingo`, check the budget and the previews in `img/flamingo/.parts/`, then `bun run sim:shots flamingo` and look at the PNGs.
5. **Descriptor:** copy `src/species/panda.cpp` to `src/species/flamingo.cpp` and edit the `Species` (name, `displayName`, geometry, anchors, capabilities, animations, biome, food, snack, parts) and add an egg look `EGG_FLAMINGO` in `src/species/egg_looks.h`.
6. **Register:** add it to `SPECIES[]` in `src/species/registry.cpp` (append only: saves index by slot).
7. **Build + flash:** `bun native && bun upload`. Hold BOOK and the flamingo's egg is in the picker.

## Project layout

Layered, one-way dependencies (`main → {render, anim, rig, species, core} → hardware`). Full detail in [`docs/architecture.md`](docs/architecture.md).

| Path | What's there |
|---|---|
| `src/pet.*` + `src/core/` | Hardware-free logic, unit-tested: care rules, schedule and catch-up, life stages, play, sky, seasons, the power stages, NL/EN text. |
| `src/species/` | The animal types, the registry, one data file per animal, egg looks. |
| `src/anim/`, `src/rig/` | The animation engine and the pet rig (parts, breathing, blink, gaze, expressions). |
| `src/art/` | **Generated** parts and props (never hand-edit). |
| `src/ui.*`, `src/render/`, `src/ui/` | The LVGL scene, the display flush, and the candy UI and screens (HUD, buttons, effects, games). |
| `src/setup/`, `src/io/` | Setup mode (access point + portal) and NVS saves. |
| `src/main.cpp` | Orchestration: loop, touch, WiFi/NTP, animal swap, power saving. |
| `test/`, `tools/` | Unity tests; the art tools, the simulator and serial helpers. |

## Docs

- [`docs/architecture.md`](docs/architecture.md): modules, invariants, the swappable-animal design.
- [`docs/development-guide.md`](docs/development-guide.md): build, flash, test, the cut tool, the simulator.
- [`docs/STATUS.md`](docs/STATUS.md): rendering internals and display gotchas.
- [`docs/PET_PROMPT.md`](docs/PET_PROMPT.md) and [`docs/part-friendly-art.md`](docs/part-friendly-art.md): making art for a new animal.
- [`openspec/specs/`](openspec/specs/): the specs of record (care rules, setup, rig, life stages, play, power saving, ...).

## Fork and credits

ImagiGotchi is by [Ben Van Mierloo](https://github.com/benvanmierloo). It started as a fork of Elliot Boney's original [Giraffegotchi](https://github.com/elliotboney/giraffegotchi) at commit `440a954`. Elliot made the original game, the first swappable-animal design and the art of the giraffe, groundhog, flamingo, cheetah and duck with their biomes and the day/night sky. Thank you, Elliot!

New since the fork: the panda, the pet rig (pets drawn from parts, compiled into the firmware instead of sprites in LittleFS), the LVGL 9.6 renderer, the kind care rules and world clock (upstream pets could die), setup mode (instead of WiFi and location in `.env`), the candy UI, hatching and growing up, play and games, Dutch, power saving and the desktop simulator. See `LICENSE`.

If you enjoy it, you can [buy me a coffee](https://www.buymeacoffee.com/benvanmierloo).
