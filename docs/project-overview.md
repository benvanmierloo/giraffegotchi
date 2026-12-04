# Project Overview — Giraffegotchi

_Updated 2026-12-04 · every animal on the pet rig; art compiled in._

## What it is

A Tamagotchi-style digital pet running as **ESP32 Arduino firmware** on the
**ESP32-2432S028R "Cheap Yellow Display" (CYD)**. It began as a giraffe and is now a
**swappable-animal platform**: each animal is one data descriptor plus a set of art parts (animations,
biome, food, parts) and you switch between them on-device. Ships with six — a giraffe (savanna), a
groundhog (meadow), a flamingo ("frances", lagoon), a cheetah ("spot", plains), a duck ("waddles", marsh)
and a panda ("oreo", bamboo grove, the default). Five buttons drive four
care meters; mood, biome, and a real-time day/night cycle are
computed on-device.

## Classification

| Attribute | Value |
|---|---|
| Project type | Embedded (ESP32 / Arduino / C++) |
| Architecture | Layered firmware + data-driven species registry |
| Build system | PlatformIO; bun task scripts (`package.json`) |
| Languages | C++ (Arduino), Python (art pipeline) |
| Entry point | `src/main.cpp` (`setup()` / `loop()`) |
| Tests | native Unity tests over the pure core and the rig's expression table (hardware-free) |

## Tech stack

| Category | Technology | Notes |
|---|---|---|
| MCU / board | ESP32-2432S028R (CYD) | ~320 KB RAM |
| Framework | Arduino via PlatformIO `espressif32` | |
| Display | LVGL 9.6 over TFT_eSPI (ILI9341) | TFT_eSPI forced onto **HSPI** (`-DUSE_HSPI_PORT=1`); LVGL flush is the only panel writer |
| Touch | XPT2046_Touchscreen | on its **own VSPI bus** |
| Art | const LVGL images in flash | parts and props cut by `tools/cut_parts.py`, compiled into the app partition (`max_app_4MB.csv`); no filesystem |
| Time | WiFi + NTP (one-shot at boot) | RTC keeps time after; solar math local |
| Persistence | NVS (`Preferences`) | per-species care blocks + active id, versioned |
| Test framework | Unity (`env:native`) | compiles `pet.cpp`, the pure `core/` files and `rig/expression.cpp` only |
| Art pipeline | Python + Pillow (`.venv`, run via bun) | `tools/clean_art.py`, then `tools/cut_parts.py` (`img/<sp>/` + `tools/parts/<sp>.toml` → `src/art/`) |
| Simulator | CMake + SDL2 + LVGL 9.6 | `tools/sim/`: the real rig on the Mac (`bun run sim`, `sim:shots`) |

## The layers

- **core** (`pet` at `src/pet.*`, plus `src/core/*`) — pure logic (meters/emotions/decay/night, solar/phase math, care, text), no hardware, unit-tested.
- **species** (`species/species.h`, `registry`, `<animal>.cpp`) — the `Species`/`AnimSpec`/`Biome` data types + registry + each animal as data.
- **anim** (`anim/engine`, `anim/pet_view`) — the data-driven animation engine (idle, tics, foreground composers, food) and the seam to the rig.
- **rig** (`rig/`, generated `art/`) — draws each animal from parts: eye-follow, blink, breathing, expressions; the picker face.
- **render** (`ui`, `render/{display,draw}`) — LVGL 9.6 scene object tree (biome layers, movers), meters/buttons/picker.
- **io** (`io/save`) — NVS per-species persistence.
- **orchestration** (`main.cpp`) — loop, touch, WiFi/NTP, the active-species pointer + atomic swap, picker, backlight.

Adding an animal touches no engine code — just art + a cut config + a descriptor + a registry line (FR10). See
[architecture.md](./architecture.md) and the README's "Adding an animal".

## Related docs

- [index.md](./index.md) · [architecture.md](./architecture.md) · [source-tree-analysis.md](./source-tree-analysis.md) · [development-guide.md](./development-guide.md) · [STATUS.md](./STATUS.md) · [PET_PROMPT.md](./PET_PROMPT.md) · [part-friendly-art.md](./part-friendly-art.md)
