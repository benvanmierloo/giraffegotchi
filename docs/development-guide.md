# Development Guide — Giraffegotchi

_Updated 2026-12-03 (LVGL renderer, `no_ota.csv` partitions)._

## Prerequisites

- **[PlatformIO](https://platformio.org/)** (`pio`).
- **[bun](https://bun.sh)** + **Python 3.12** — for the art pipeline and the command shortcuts.
- **A CYD board** (ESP32-2432S028R) + USB. Find the port with `ls /dev/cu.*usbserial*`.

One-time: `bun setup` creates `.venv/` and installs Pillow (Python 3.14 has no Pillow wheels yet, so the venv pins 3.12).

## Commands (`package.json` bun scripts)

| Command | Raw equivalent |
|---|---|
| `bun run help` | (lists these commands) |
| `bun compile` | `pio run -e esp32dev` |
| `bun upload` | `pio run -e esp32dev -t upload` |
| `bun uploadfs` | `pio run -e esp32dev -t uploadfs` |
| `bun flash` | `pio run -e esp32dev -t upload && pio run -e esp32dev -t uploadfs` (two runs: one `pio run` with both `-t` targets uploads the FS image twice and skips the firmware) |
| `bun native` | `pio test -e native` |
| `bun monitor` | `pio device monitor -e esp32dev` |
| `bun prep [name]` | `.venv/bin/python tools/prep_sprite.py [name]` |

- **Partitions:** `board_build.partitions = no_ota.csv` (stock table, OTA slot dropped): app 2 MB at `0x10000`, LittleFS `0x1E0000` (1.875 MB) at `0x210000`, NVS unchanged (saves survive). `tools/prep_sprite.py` `FS_BUDGET = 0x1E0000` must match. LittleFS moved, so the **first flash after the repartition must be `bun flash`** (firmware + FS). No OTA updates.
- **Optimization:** built `-O2` (`build_unflags = -Os`) — LVGL's software renderer is ~25% faster than at Arduino's `-Os`.
- **`bun upload`** for code-only changes; **`bun flash`** (or `bun uploadfs`) whenever `data/` sprites changed. After `uploadfs`, the firmware reads each PNG from flash on draw.
- Port "busy or doesn't exist" ≈ board unplugged or a serial monitor holding it.

## Environments

`platformio.ini`:

| Env | Target | Compiles | Use |
|---|---|---|---|
| `esp32dev` | ESP32 | all of `src/` (+ LVGL via `include/lv_conf.h`) | build + flash (upright only; no flipped env) |
| `native` | host | `pet.cpp` + `core/sky.cpp` (`build_src_filter`) | unit tests, no board |

## Configuration (`.env`)

WiFi + location in a gitignored `.env`, injected as build flags by `tools/load_env.py`:

```ini
WIFI_SSID="Your Network"
WIFI_PW="your-password"
LAT=30.0858
LON=-97.8403
TZ=CST6CDT,M3.2.0,M11.1.0
```

No `.env` → still builds, skips WiFi/NTP, stays daytime.

## Art pipeline

Source art is **transparent-background**, in per-species folders:

```
img/<species>/*.png          body poses   -> data/<species>/<pose>.png   (150x160, or per BODY_SIZES)
img/<species>/objects/*.png  props/food   -> data/<species>/<name>.png   (small, per OBJECT_SIZES)
img/<species>/icon.png       picker icon  -> data/<species>/icon.png      (64x64)
```

`bun prep` (all) or `bun prep <species>` (one). `prep_sprite.py`:
- keys **alpha → magenta** (`0xF81F`; the firmware turns it into real alpha when it decodes a sprite); opaque legacy art falls back to border-bg keying,
- auto-discovers species + poses (no hardcoded pose list; single-frame blink is fine),
- **aligns** a species' idle/emotion frames to a common bbox so the body doesn't jump between poses (kick/dead framed individually),
- despeckles stray edge pixels, sizes by asset type,
- reports the LittleFS budget and **exits non-zero if over** (so `uploadfs` can't silently truncate).

Then `bun uploadfs`. Magenta must never appear inside a silhouette (it's the transparency key; `render/sprite.cpp` reads the first decoded pixel as the key and writes alpha 0 for it into an RGB565A8 buffer — after that nothing knows about magenta).

## Adding an animal

Data + art only — no engine changes. Full human steps: the **Adding an animal** section in the top-level [README](../README.md#adding-an-animal). Using an AI agent: [`adding-an-animal-agent.md`](adding-an-animal-agent.md) (the playbook — encodes invariants, the food+biome rule, and the ask-the-human-for-a-name step). Flow: drop `img/<name>/` art → `bun run cleanart <name>` (bg-remove + align; re-runnable after adding one pose) → `bun prep <name>` → add `src/species/<name>.cpp` (copy `groundhog.cpp`; give it its own food + biome) → register in `registry.cpp` → `bun native && bun compile` → `bun flash`.

## Testing

- **`core` (pet + sky) is the tested surface** — 43 Unity tests (`test/test_pet`, `test/test_sky`) cover decay/clamp/poop/emotion/night/load and the solar/phase math. They run on `native` (no hardware includes) — keep it that way.
- `render`/`anim`/`species`/`io`/`main` are hardware-bound; verify by flashing + watching the device and the serial traces (`[daynight]`, `[save]`, `[swap]`, `[prank]`).
- The Epic 1 behavior-neutral A/B baseline lives in `_bmad-output/implementation-artifacts/epic1-baseline.md` — a good on-device checklist after render changes.

## Conventions

- One-way layer deps: `main → {render, anim, species, core} → hardware`. `core`/`species` are hardware-free.
- Everything species-specific (paths, geometry, anchors, palette, anims, food) lives **only** in the `Species` descriptor — no giraffe-isms in render/anim/main.
- LVGL is the only renderer: only the flush in `render/display.cpp` writes to the panel. The scene is an object tree created once at boot (`ui::buildScene`, `anim::buildForeground`, `ui::buildControls`); afterwards objects are only moved/shown/hidden/invalidated.
- Custom draw callbacks use the `draw::` helpers (`render/draw.h`), which cull against the clip area — keep procedural art cheap.
- Heap is tight (no PSRAM): no per-frame or per-animation big mallocs. Watch the `[heap]` serial lines; an LVGL assert logs `[lv-assert]` and restarts.
- Constants are `static constexpr`/`static const` with an inline rationale; comments explain **why**.
