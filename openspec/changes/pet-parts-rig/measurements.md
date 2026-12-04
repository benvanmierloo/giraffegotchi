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
