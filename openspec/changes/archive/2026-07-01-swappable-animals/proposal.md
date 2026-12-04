# Proposal

> **Retroactive change.** This work was planned and built with BMAD (2026-06-30 / 2026-07-01), before
> the project used OpenSpec. The BMAD artifacts were moved here on 2026-12-04, unchanged apart from path
> references, so nothing is lost. It has no delta specs: `openspec/specs/` did not exist yet, and much of the mechanism below
> (sprite PNGs on LittleFS, the compositing band, the magenta key, `restoreBg`, the prank death) was
> later replaced by `2026-12-03-migrate-render-to-lvgl`, `2026-12-04-pet-parts-rig`,
> `2026-12-04-parts-all-animals` and `2026-12-04-kind-care-rules`. The live behaviour is in
> `openspec/specs/`.

## Why

The giraffe was hardcoded across `main.cpp` and `ui.cpp`: sprite paths, geometry, anchors, the savanna
and its palettes. Adding a second animal meant forking code. The goal was to make the giraffe **one
data descriptor in a species registry**, with animals switchable **on-device**, each carrying its own
animations (played by a data-driven engine) and its own biome.

## What Changes

- Extract the pure logic: `core/sky` (solar / phase math, native-tested) and `io/save` (NVS).
- Add the `Species` descriptor + registry; route every giraffe fact (paths, geometry, anchors) through it
  and size the pose / band buffers from the active descriptor.
- A data-driven animation engine with one pose writer per frame by priority, foreground composers, and
  named capability hooks (kick, kite) for moves that aren't data. Food comes from the descriptor.
- The scene renders the active **biome** from data (palette table, horizon, grass, props, critters), with
  named prop draw hooks (the acacia tree).
- A latched, atomic runtime species swap at the top of `loop()`, per-animal care state in NVS
  (`SAVE_MAGIC` bump, registry-validated id), and the on-device picker (long-press BOOK → modal grid).
- The groundhog as a test fixture from Epic 2, graduating to a full second pet; the art pipeline keys
  transparent per-species art and the build fails on an over-budget flash.

## Capabilities

None recorded (pre-OpenSpec). The requirements were FR1–FR12, NFR1–NFR8 and UX-DR1–7 in `epics.md`.
Their current form lives in `openspec/specs/` (mainly `scene-rendering`, `touch-controls`,
`animal-parts`, `care-rules`).

## Artifacts in this folder

| File | What it is (BMAD original) |
|---|---|
| `design.md` | The architecture spine, AD-1..AD-15 (`ARCHITECTURE-SPINE.md`). Source comments cite these AD ids. |
| `epics.md` | The epic / story breakdown: FR/NFR/UX-DR inventory, coverage map, 5 epics, 23 stories with acceptance criteria. |
| `tasks.md` | Index of the 23 stories with the commit that implemented each (written during the move). |
| `baseline.md` | Story 1.1: the behaviour-neutral verification baseline (frozen giraffe literals, on-device A/B checklist). |
| `ux/DESIGN.md`, `ux/EXPERIENCE.md` | The animal-selector UX spine (visual tokens; flow, states, primitives). |
| `reviews/` | The three reviewer gates on the spine: adversarial (state ownership → AD-10), swap adversarial (AD-11..15), version check (stack table). |
| `decision-logs/` | BMAD's running decision logs (`.memlog.md`): architecture, UX, and the party-mode epic roundtable. |

## Impact

- **Code:** `src/core/sky.*`, `src/io/save.*`, `src/species/*`, `src/anim/engine.*`, `src/ui.*`,
  `src/main.cpp`, `tools/prep_sprite.py` (since removed), `test/test_sky`.
- **Commits:** `96d944e` (Story 1.2) … `53b9b71` (Story 5.3), all 2026-07-01; see `tasks.md`.
