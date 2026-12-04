# Measurements (pet-parts-rig)

## 3.5 Heap gate (2026-12-04, board, `-DDEBUG_KEYS`, WiFi/NTP on, panda active)

Like-for-like: the same firmware twice, once with `PANDA.parts = nullptr` (the panda drawn from
its pose PNGs) and once with `&PANDA_PARTSET` (the rig). The rig objects (container + 15 slot
images) are created in both builds; only the attach differs.

| Build point | `parts = nullptr` (sprite) | `&PANDA_PARTSET` (rig) | Δ |
|---|---|---|---|
| `[heap] rig attached` | free=89728 largest8bit=17396 | free=89748 largest8bit=17396 | +20 / 0 |
| `[heap] setup done` | free=75944 largest8bit=17396 | free=75960 largest8bit=17396 | +16 / 0 |
| `h` after picker open + back | free=75356 largest8bit=14324 | free=74984 largest8bit=13812 | −372 / −512 |
| `h` after six swaps (panda → … → panda) | — | free=75016 largest8bit=13812 | |

Raw lines (rig build):

```
[rig] panda attached: 58300 B of parts in the 72000 B arena (8418 us)
[heap] rig attached: free=89748 largest8bit=17396 minfree=73216
[heap] setup done: free=75960 largest8bit=17396 minfree=73216
[rig] panda rig: 84 frames, 19.3 ms avg, 31.3 ms max, free=74980 largest8bit=17396
```

Result: **pass** (within 4 KB at every point; the arena is the pose buffer, no new heap).
The picker's close leaves the largest block ~13.8–14.3 KB in both builds (its async delete),
which predates this change. Re-copying the 58,300 B RAM tier takes ~8.4 ms (attach at boot,
picker close and swap).

`[rig]` frame times here are the whole screen at idle (scenery sway, clouds, the breathing
panda), ~25 refreshes/s: panda rig 19–23 ms avg, the giraffe sprite 25–28 ms avg, the panda
sprite 19–24 ms avg. The finger-drag measurement (6.2) is still to do.

## Group 4 (expressions), same board, `-DDEBUG_KEYS`, panda active

RAM tier grew to 65,556 B (star eyes + grin promoted); the re-copy takes ~9.5 ms.

```
[rig] panda attached: 65556 B of parts in the 72000 B arena (9673 us)
[heap] rig attached: free=89660 largest8bit=17396 minfree=73064
[heap] setup done: free=75852 largest8bit=17396 minfree=73064
```

Cycling every expression with `e` (2 s each): 22–28 ms avg per 3 s window, except the window
holding Sleepy and Sick: 43.7 ms avg, 86.8 ms max. Measured separately below: Sleepy is the slow
one.

## Release build vs before this change (panda active, WiFi/NTP on)

| Build | `[heap] lvgl display` | `[heap] setup done` | firmware |
|---|---|---|---|
| `ab2f7b0` (before groups 3–4, panda from sprites) | free=103816 largest=19444 | free=80032 largest=19444 | 1,319,541 B |
| group 4 (panda on the rig) | free=102184 largest=17396 | free=76140 largest=17396 | 1,540,637 B (73.5 %) |

Free heap is 3.9 KB lower: +1.6 KB static RAM (the rig's per-role descriptor table and slot
caches, visible already at `[heap] boot`) and +2.3 KB of LVGL objects (the rig container + 15 slot
images, `scene objects` → `rig attached`). The largest block is 2 KB smaller from the first
LVGL point on, before any rig code runs, so it comes from the bigger .bss shifting the heap
layout, not from the arena. Within the spec's 4 KB, but close: a later change that adds heap
should look here first (the 38-entry `dsc_` table in `PetRig` could shrink to the RAM-tier
roles only, ~0.6 KB).

## Care actions + per-expression frame time (DEBUG_KEYS, panda on the rig)

`D` (day), FEED, DRINK, PLAY ×3 (butterfly, bubbles, kick: `[ball] panda: ok`), CLEAN, daydream,
`S` (school: hidden) → `H` (home): no crash, no `[lv-assert]`. FEED's first food decode keeps its
4.8 KB food buffer (the existing per-species food cache): free 74,880 → 69,932, largest 17,396 →
12,788, then flat to the end of the run.

Parked on one expression (3 s windows): **Sleepy 48–53 ms avg** (max ~73 ms; the sleep Z's drift
over the 23 KB flash-tier sleep gear, which also covers the head), **Sick 21–28 ms** (so the
sick face is not the slow one), others 22–28 ms. Finding for 5.3 / 6.2: the sleeping panda redraws
slowly; options are moving the Z's clear of the gear, or splitting the gear so less of it is
flash-blitted per invalidated area.

Follow-up (place the parts right after every attach, so a picker closed by touch inside
`lv_timer_handler()` never renders a frame without the panda): `setup done` now reads free=75,680
(release) / 75,460 (debug), ~460 B lower, because the slots' first placement (LVGL local style
props for scale/position) now happens inside setup instead of on the first frame. Steady state is
unchanged: the first debug `[rig]` lines read free=74,880 after this vs 74,872 before.
