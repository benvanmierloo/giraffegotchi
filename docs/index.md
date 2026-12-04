# Giraffegotchi — Documentation Index

_Updated 2026-12-04 · every animal on the pet rig; art compiled in · entry point for AI-assisted development._

## Project overview

- **Type:** Embedded (ESP32 / Arduino / C++) · layered firmware + data-driven species registry
- **Primary language:** C++ (Arduino), Python tooling, bun task scripts
- **Build system:** PlatformIO (`esp32dev` firmware env + `native` test env)
- **Architecture:** Single-threaded `loop()` over an LVGL 9.6 object tree (the only renderer); the pet is
  **one data descriptor in a registry**, animals swappable on-device. Layers:
  `main → {render, anim, rig, species, core} → hardware`.

## Quick reference

- **Entry point:** `src/main.cpp` (`setup()` / `loop()` + active-species pointer + swap)
- **Pure core:** `src/pet.{h,cpp}` + `src/core/*` — native unit tests, no hardware
- **Add an animal:** drop art → `bun run cleanart <name>` → `tools/parts/<name>.toml` → `bun run cutparts <name>` → `src/species/<name>.cpp` → register → `bun upload`. See the [README](../README.md#adding-an-animal).
- **Board:** ESP32-2432S028R "Cheap Yellow Display" (ILI9341 + XPT2046)

## Documentation

- [Architecture](./architecture.md) — as-built layers, the species descriptor, live swap, invariants
- [Project Overview](./project-overview.md) — what it is, tech stack, module roles
- [Source Tree Analysis](./source-tree-analysis.md) — annotated directory tree
- [Development Guide](./development-guide.md) — bun commands, build/flash/test, the cut tool, the simulator, adding an animal
- [STATUS.md](./STATUS.md) — rendering internals, the LVGL object tree, display gotchas
- [PET_PROMPT.md](./PET_PROMPT.md) — AI image-gen prompt for a new animal's pose set
- [part-friendly-art.md](./part-friendly-art.md) — how to draw an animal so it cuts cleanly into parts
- [adding-an-animal-agent.md](./adding-an-animal-agent.md) — the step-by-step playbook for an AI agent
- `openspec/changes/archive/2026-07-01-swappable-animals/` — the architecture spine (AD-1..15) + epic/story backlog the refactor was built from
- `openspec/changes/archive/2026-07-01-swappable-animals/baseline.md` — the behavior-neutral A/B baseline

## Getting started

1. `bun setup` — one-time: `.venv` + Pillow for the art pipeline (clean + cut).
2. `bun native` — confirm the unit tests pass.
3. `bun compile` — build firmware; `bun upload` — firmware + all art (compiled in); `bun run sim` — the desktop simulator. See [development-guide.md](./development-guide.md) for `.env` + ports.
