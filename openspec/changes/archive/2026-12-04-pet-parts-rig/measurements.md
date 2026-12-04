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
| **final (groups 5–7, archived)** | free=102676 largest=18420 | **free=76756 largest=18420** | 1,542,197 B (73.5 %) |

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

## Group 5 (animations on the rig), board, `-DDEBUG_KEYS`, panda active, WiFi/NTP on

The `[rig]` line now also reports **the pet's own draw time** ("pet parts"): the rig
container's `LV_EVENT_DRAW_MAIN_BEGIN` .. `DRAW_POST_END`, summed over the areas of each
refresh (without an OS, LVGL's software renderer draws synchronously, so this is the parts'
blit cost). The whole-refresh figure still includes the scenery and the SPI flush.

`PetRig::dsc_` (38 descriptors) became a 16-entry RAM-tier table + a role index (~630 B less
.bss). Debug `setup done`: free=75,956–76,536, largest 17,396–18,420 across runs (it was
75,460 / 17,396 before group 5; the largest block moves by 1 KB between builds with the
object layout).

**Head anchor** (`petHeadAnchor`, logged 1/s): `1 x=156 y=39..41 halfW=53` for the panda (y
follows the 2 px breathing bob), `0 (hidden)` while away (`a`), `0 (sprite species)` for the
giraffe / groundhog.

**Sleep.** Parked on Sleepy (`e`): the frame time came from the sleep Z's, not the sleep gear.

| Sleepy, 3 s windows | whole refresh avg | pet parts avg |
|---|---|---|
| before group 5 (3 Z objects at the descriptor anchors, over the gear) | 48–53 ms | — |
| live anchors (Z's beside the head, clear of the gear) | 42–46 ms | 3–5 ms |
| same, Z's switched off (temporary A/B key) | 22.6–23.2 ms | 3–4 ms |
| groundhog sprite, Sleepy (no rig at all) | 39–46 ms | — |
| **one Z box (all 3 Z's in one object)** | 32–38 ms | 3–4 ms |
| **one Z box + 10 fps steps (shipped)** | **25–29 ms** | 2–4 ms |

So the slow sleep predates the rig (the groundhog shows it too): every invalidated area costs a
scene pass, and three Z's moving every frame made up to six areas a frame.

**Kick** (`k` ×3, then the same with the pet hidden by `a`):

| | whole refresh avg | whole refresh max | pet parts max |
|---|---|---|---|
| panda on the rig | 39–44 ms | 74–86 ms | 14–18.5 ms |
| pet hidden (ball + scene only) | 30–31 ms | 54–59 ms | — |

The pet's own draw stays under 40 ms (max 18.5 ms), but the whole-refresh max is over 40 ms
even without the pet: the rotating ball alone takes the frame to 54–59 ms. The kick bodies are
flash-tier (25 KB each, no arena room left); swapping them invalidates the body rectangle, so
the scene behind it is redrawn too (+~25 ms on the worst frame).

Care actions (`f d p p p k c z`), away/back, Sleepy via `e` and via `N` + `b` (tuck-in), and a
swap to the giraffe and the groundhog ran without a crash or `[lv-assert]`. FEED's first food
decode still keeps its 4.8 KB buffer (largest 18,420 → 13,300), as before this change.

## 6.1 / 6.2 Proportions and frame time (board, `-DDEBUG_KEYS`, panda, forced day)

Nobody could touch the board, so the "finger" is the `DEBUG_KEYS` `w` sweep: a synthetic
pointer, pressed, tracing a 260×190 px figure over the whole screen every 2.5 s for 10 s, fed
to the rig only (not to the LVGL indev, so no button fires). It is a worst case: the eyes and
the head lean change almost every frame, and the mouth opens whenever it crosses the pet.

`g` (baby, 600 ms tween), head anchor at 10 Hz during the tween:
`x=156 y=41 halfW=53` → `y=90 halfW=37` → `y=104 halfW=33` → `y=107 halfW=32` → rests at
`y=108 halfW=32`; back to grown-up: `y=40..41 halfW=53`. The sim (`--toggle-at`) shows the
feet planted on y=191 through the tween.

3 s windows fully inside a sweep:

| Sweep | whole refresh avg | whole max | pet parts avg | pet parts max |
|---|---|---|---|---|
| grown-up | 36.0–36.5 ms | 70–71 ms | 5.4–5.6 ms | 11.6 ms |
| baby | 27.4–29.6 ms | 51–60 ms | 5.3–6.2 ms | 17.5 ms |
| pet hidden (`a`): scenery only | 16.4–19.7 ms | 29–33 ms | — | — |

Against the spec (grown-up ≤ 20 ms avg, baby ≤ 33 ms avg):
- **The pet's own redraw** (its parts' blits) is 5–6 ms at both sizes: well within.
- **Whole refresh minus the scenery-only baseline** (the pet's full cost, including the
  scene redrawn behind it and the SPI flush of its area): grown-up ~16–20 ms, baby ~8–13 ms.
  Within, the grown-up one only just.
- **The whole refresh** is over 20 ms for the grown-up (36 ms) because the scenery alone is
  16–20 ms; the baby (27–30 ms) is within 33 ms.

The baby is within budget by every measure, so no pre-scaled baby parts were cut. The
grown-up is cheaper per part but costs more per frame than the baby, because each head-lean
step redraws and flushes a bigger rectangle (head ~106×89 px).

## 7.1 Soak (board, `-DDEBUG_KEYS`, panda active, 1,810 s)

Driven by serial keys, a 150 s cycle twelve times: FEED, DRINK, PLAY ×3 (butterfly, bubbles,
kick), poop + CLEAN, a daydream, a snack, a 10 s finger sweep, a picker open + close (`P`/`B`),
a heap probe. On top of that: two full swap round-trips (panda → giraffe → … → panda, cycles 2
and 5), baby proportions with a sweep twice, away/back once, and one night (`N` + `b`
tuck-in, ~48 s asleep, then `D`).

- One boot, no panic, no `[lv-assert]`, no reboot (`serial_capture`: crash=no).
- `[heap] minute` (30 lines): free 70,420–70,748, largest block 9,204 from the first picker
  close to the end (13,300 before it). Flat: no leak across 12 picker round-trips, 12 swaps,
  12 kicks and the night.
- The largest free block settles at ~9.2 KB once FEED's food buffer (4.8 KB, kept by the
  per-species food cache) and the picker's async delete have both happened. Both predate this
  change; nothing in the soak needed a bigger block, but it is the tightest number on the board.
- `[rig]` 3 s windows (577): whole-refresh avg 20.2–40.9 ms (median 25.2), the pet's own draw
  max ≤ 18.5 ms; the ~177 ms single frames are the full-screen repaints (picker close, swap,
  day/night).
- Side effect: the panda's weight dipped 14 → 10 during the soak (twelve snacks and plays in 30 min) and reloaded as 12.

## Final heap verdict (release build, panda active)

`[heap] setup done: free=76,756 largest8bit=18,420`, against 80,032 / 19,444 before groups 3–4
(`ab2f7b0`): **−3.3 KB free, −1.0 KB largest block, inside the spec's 4 KB.** Group 5 won back
~630 B by giving `PetRig` descriptors only for the RAM-tier roles.
