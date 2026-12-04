# Tasks

Index of the BMAD stories, written when the artifacts moved to OpenSpec (2026-12-04). The full
stories, with their acceptance criteria, are in `epics.md`. Every story was implemented and committed
on 2026-07-01; the hash is the story's commit on `main`.

## 1. Species Foundation

- [x] 1.1 Behaviour-neutral verification baseline (`baseline.md`) — `e7c2b55`
- [x] 1.2 Extract the `sky` module — `96d944e`
- [x] 1.3 Extract the `save` module — `8b07f4b`
- [x] 1.4 `Species` descriptor and registry, giraffe the sole entry — `3fd582c`
- [x] 1.5 Giraffe sprite paths through the descriptor — `9d786c1`
- [x] 1.6 Buffers and geometry from the descriptor — `9bd1061`

## 2. Data-Driven Animations

- [x] 2.1 Animation data model, engine, pose-writer contract — `3ced706`
- [x] 2.2 Happy rotation and idle tics on the engine — `5dcf955`
- [x] 2.3 Band-composited animations, anchors from the descriptor — `e71bf2a`
- [x] 2.4 Capability hooks for signature moves (kick, kite) — `4ece9f6`
- [x] 2.5 Food from the descriptor — `dbeeffd`
- [x] 2.6 Groundhog fixture + dev active-species override — `b82f792`

## 3. Swappable Worlds

- [x] 3.1 Biome data model and palette ownership — `159d21e`
- [x] 3.2 Scene props to biome data — `f1b23a3`
- [x] 3.3 Biome-specific prop draw hooks — `e0fc54b`
- [x] 3.4 Groundhog biome — `dc279ee`

## 4. Live Animal Swap

- [x] 4.1 Atomic swap mechanism (dev serial trigger) — `10fc9c0`
- [x] 4.2 Per-animal state in NVS — `ced9b8a`
- [x] 4.3 Long-press BOOK primitive — `0d90476`
- [x] 4.4 Animal-select picker screen — `22ca9c3`

## 5. Second Animal (Groundhog graduates)

- [x] 5.1 Prep rework for transparent per-species art — `6cc46be`
- [x] 5.2 Groundhog complete art and descriptor — `9455b4d`
- [x] 5.3 Flash-budget validation (build fails over budget) — `53b9b71`

Other commits in the same run (not stories): `a7e0a2b` (track the BMAD artifacts), `06ac0b8`, `d16a70c`,
`71615c9`, `aae6cf9`, `ac6c3fc`, `5125eaa`, `186e222`, `fbb3264`, `b06f096`.
