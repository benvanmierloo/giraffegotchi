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
holding Sleepy (sleep gear, 23 KB from flash) and Sick (sick face, 21 KB from flash): 43.7 ms avg,
86.8 ms max. The big flash-tier overlays are the expensive ones; 6.2 should measure Sleepy and
Sick on their own, and promoting them to RAM doesn't fit (6.4 KB of the arena left).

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
