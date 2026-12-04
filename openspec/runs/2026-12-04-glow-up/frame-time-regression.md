# Frame-time regression (2026-12-04)

After `candy-redesign` and `hatch-and-grow` merged, the parts-all-animals integration run
(archive `2026-12-04-parts-all-animals/measurements.md`, Part C) measured 48–72 ms frame
averages (cheetah worst 3 s window 125 ms), against 24–32 ms in Part B. The pet's own
draw time was only 5–8 ms.

## Root causes

Measured on the board with a new DEBUG_KEYS frame profiler (`src/render/frame_prof.*`,
key `0`) and A/B keys (`1` decor off, `2` scenery off, `3` top bar off, `4` action bar off).

1. **The season decor, not the top bar or the action bar.** Today is in December, so
   `decor` shows snow: a full-screen layer drawing drifts along the horizon, and `fx`
   spawns up to 6 ambient flakes. A/B on the flamingo: decor off took the average from
   ~70 ms to ~27 ms (the Part B level). Hiding the top bar or the action bar changed
   nothing. Part C ran on the same December day, after decor existed; Part B ran before
   decor was merged.
2. **Every invalidated area is a whole scene pass (~1.9 ms measured).** The `6` probe
   adds four 1×1 sky areas a loop: +7.5 ms a frame, about 1.9 ms a pass. Four 40×40
   areas cost barely more than four 1×1 ones, so the pass count matters, not the pixels.
   LVGL only joins areas that touch. Idle, a refresh had 13–20 areas: up to 16 swaying
   grass blades, 2 clouds, 3 birds, the butterfly, a few pet parts, plus 6 flakes moving
   every frame.
3. **LVGL's 32-slot area buffer overflowed into full-screen redraws.** With the flakes on
   top, a refresh sometimes collected more than 32 distinct areas (60–110 raw
   invalidations a refresh). LVGL then redraws the whole screen (~150–200 ms). That
   happened 2–8 times per 3 s window: these are the 150–200 ms max frames, and a large
   share of the average.
4. **Full-screen custom-draw layers ran in every area.** The decor layer, the grass and
   the trees covered the whole screen, so their callbacks ran (and culled) for every
   flake, bird and pet-part area. The snow drifts were drawn in every grass-blade area,
   as LVGL radius rects, with the circle mask rebuilt each time (`LV_CACHE_DEF_SIZE 0`).
5. **Each LVGL primitive is a draw task costing ~50–90 µs.** The procedural art issues
   many tiny ones. A grass blade is ~10 one-pixel runs, so the grass layer cost
   ~1.5 ms per area.

## Fixes (commits on `glow-up`)

| Commit | What |
|---|---|
| 163fdfd, de9c6ff | DEBUG_KEYS tooling: frame profiler `0`, object dump `9`, accept the naming keypad `8`, A/B `1`–`4`, pass-cost probe `6`, the growing-up party without a touch `7` |
| 20bab28 | decor: the full-screen layer is split into the bunting/lights strip and a drift band along the horizon |
| 68aeda7 | fx: ambient particles step together every 66 ms (about 2 px a step) instead of every frame; care bursts unchanged |
| b41e25b | scene: grass invalidations clustered (≤4 areas); grass/tree layers sized to their rows; the sky claims COVER, so areas start at the sky instead of the transparent screen and root |
| 25e0470 | draw: opaque rects and circle/pill fills are written straight into the RGB565 buffer (rects pixel-identical; pills get their own AA edge), with a fallback to LVGL |
| 32b7f93 | display: invalidated areas are coalesced as they arrive. An area merges into the pending one whose box grows least when that adds under 2,000 px, and always when the 32-slot buffer is nearly full |

The look is unchanged except for two things. Ambient particles move in ~2 px steps at
15 Hz. Circle edges are anti-aliased by our own code. A sim before/after pixel diff of
23 static scenes (eggs, gifts, bath, bedtime, picker, lights, night, play) finds only
edge-AA deltas, max channel delta ≤ 50 of 255, and flake positions.

## Measurements

Board: DEBUG_KEYS builds of the same tree. "before" = 163fdfd (the render code as at db80b36
plus the debug keys); "after" = de9c6ff. Idle, nothing pressed. Each condition is one
reboot. The panda then the five others via `s`, each ~36 s (the first two 3 s windows after
a swap are dropped, so ~10 windows per animal). Numbers are frame-weighted averages of the
`[rig]` 3 s windows (render + flush of refreshes that drew), the worst 3 s window, the
longest single frame, and frames drawn per second (LVGL refreshes at most every 33 ms,
so ~28 fps is the ceiling). The panda is grown-up (stage 4, gifts 0x07); the others are
babies (stage 1, as on the board). **Caveat:** the runs fell in school hours. The panda
(and the giraffe's first ~9 s) were "at school", so the rig was hidden in those windows.
The other five animals were at home. The grown-up panda was therefore re-measured at
home (below). Free heap at idle: 104.6–105.3 KB in
both builds, largest block 38,900 B throughout.

### No season (decor off, key 1)

| animal | before avg / worst 3 s / max frame / fps | after avg / worst 3 s / max frame / fps |
|---|---|---|
| panda (grown-up, at school: pet not drawn) | 24.6 / 47.5 / 138 / 25.6 | 13.7 / 20.3 / 55 / 28.0 |
| giraffe (baby) | 30.5 / 38.7 / 168 / 24.2 | 16.2 / 20.8 / 141 / 27.3 |
| groundhog (baby) | 26.6 / 32.3 / 56 / 25.5 | 14.9 / 17.7 / 32 / 27.7 |
| flamingo (baby) | 29.9 / 34.2 / 70 / 24.4 | 15.1 / 18.3 / 30 / 27.6 |
| cheetah (baby) | 33.9 / 39.3 / 96 / 22.5 | 16.7 / 20.3 / 46 / 27.0 |
| duck (baby) | 30.7 / 39.7 / 74 / 23.9 | 15.7 / 19.4 / 49 / 27.3 |

### Snow (today, 12-04)

| animal | before avg / worst 3 s / max frame / fps | after avg / worst 3 s / max frame / fps |
|---|---|---|
| panda (grown-up, at school: pet not drawn) | 44.8 / 56.8 / 90 / 18.7 | 19.3 / 21.1 / 36 / 28.1 |
| giraffe (baby) | 71.3 / 81.9 / 191 / 12.3 | 26.0 / 32.4 / 153 / 25.1 |
| groundhog (baby) | 60.1 / 68.4 / 168 / 14.2 | 23.2 / 27.1 / 51 / 26.1 |
| flamingo (baby) | 74.4 / 89.1 / 176 / 11.8 | 23.6 / 26.6 / 45 / 26.1 |
| cheetah (baby) | 89.0 / 129.9 / 187 / 10.1 | 27.1 / 32.0 / 70 / 24.4 |
| duck (baby) | 79.9 / 94.1 / 186 / 11.2 | 25.7 / 29.2 / 68 / 25.3 |

### Snow + lights (key J -> 12-24)

| animal | before avg / worst 3 s / max frame / fps | after avg / worst 3 s / max frame / fps |
|---|---|---|
| panda (grown-up, at school: pet not drawn) | 44.3 / 52.5 / 163 / 18.6 | 19.4 / 26.3 / 68 / 27.7 |
| giraffe (baby) | 76.9 / 87.9 / 203 / 11.6 | 27.2 / 30.8 / 150 / 24.6 |
| groundhog (baby) | 65.8 / 73.6 / 183 / 13.2 | 25.0 / 27.9 / 49 / 25.5 |
| flamingo (baby) | 84.8 / 115.2 / 185 / 10.6 | 25.0 / 27.1 / 46 / 25.7 |
| cheetah (baby) | 97.0 / 119.7 / 208 / 9.4 | 27.3 / 33.1 / 71 / 24.6 |
| duck (baby) | 88.6 / 112.0 / 200 / 10.2 | 27.3 / 31.6 / 64 / 24.3 |

### Reference: grown-up panda at home

One reboot per build: `H` (call home) at 27 s, then ~40 s of idle snow (today), `J` ×6
to 12-24 for ~40 s of snow + lights, then `1` for ~40 s with no season. The rig was
drawn in every window (pet parts ≥ 2.5 ms).

| condition | before avg / worst 3 s / max frame / fps | after avg / worst 3 s / max frame / fps |
|---|---|---|
| no season | 27.7 / 31.1 / 97 / 24.8 | 18.0 / 20.4 / 72 / 26.3 |
| snow | 58.7 / 66.3 / 119 / 14.6 | 26.8 / 30.8 / 89 / 24.5 |
| snow + lights | 64.6 / 71.6 / 134 / 13.4 | 28.9 / 34.7 / 98 / 23.4 |

Target (≤ 35 ms idle, grown-up panda as the reference): met in every condition. Grown-up
panda 58.7 → 26.8 ms under snow, 64.6 → 28.9 ms with lights. Worst animal (cheetah)
89.0 → 27.1 ms, worst window 129.9 → 32.0 ms. Without decor the scene is back below
Part B's 24–32 ms (now 14–18 ms).

The ~125–155 ms single max frames in the tables are the first window after a swap (or
the pet coming home), which repaints the whole scene. They are not idle overflow. The
profiler windows in the after build showed no full-screen refreshes at idle (before: 2–8
per 3 s).

Pass-cost calibration (cheetah, decor off, `6` probe): baseline 22.5 ms; + four 1×1 sky
areas a loop → ~30 ms (+1.9 ms a pass); + four 40×40 areas → ~31 ms (pixels are cheap,
passes are not).


## Checks

- `pio test -e native`: 99/99 pass.
- Functional run (after build, DEBUG_KEYS, ~250 s, every animal in turn): 12× `e`, `f d p k`,
  `c` bath on/off, `z q y n`, `a a` away, `P B` picker, `N D`, `h`, `s`. `serial:capture`
  exit 0. All six night/day pairs and swaps logged. No assert, panic or reboot. 72 emotion overrides; picker open ~87.4 KB free,
  largest block 34,804 B.
- Heap: `[heap] setup done` (DEBUG_KEYS, same NVS) 106,200 → 105,848 free (−352 B: the
  drift object and two event callbacks). Largest block 38,900 B unchanged. That same-NVS
  A/B is the number for these fixes. Release build at the end: 111,200 free / 38,900
  largest. The Part C figure of 116,024 (release at 54355c2) predates the hatch-and-grow 4–5
  and play-and-games 2–5 merges. It also predates this run's NVS changes (names, grown
  panda, gifts), which alone cost ~2.1 KB in the debug build (108,304 → 106,200 on
  unchanged render code). The remaining ~2.4 KB is not isolated.
- Firmware: 2,652,069 B release (65.3 % of the 3.875 MB app slot).
- Sim: a before/after diff of 23 scenes (6 eggs, 6 gifts, bath, bedtime, picker, night,
  lights, pumpkin, kick, dream, eat, say, grown panda). `kick`, `dream`, `eat`, `say`,
  `night_giraffe`, `picker` and `gift_band` are pixel-identical. The others differ only
  on anti-aliased circle edges: up to 6,750 px at 3× scale, max channel delta 16–50. In
  `lights`/`pumpkin` the ambient particles also sit at different positions. Zoomed
  side-by-sides (drifts, egg spots, bulbs, blanket) look the same.
- Not covered by the sim: it renders full-frame (`LV_DISPLAY_RENDER_MODE_DIRECT`) and
  does not build `render/display.cpp`. So the area coalescing and the direct writes into
  24-row partial chunks (offset from `buf_area`) are serial-verified only. A morning
  check asks for eyes on trails and chunk-boundary banding.
- Coverage: the five non-panda animals were measured as babies (smaller rigs). A grown-up
  cheetah or duck was not measured; it may add a few ms. Stage is monotonic, so they were
  not aged. Averages meet ≤ 35 ms everywhere (worst 28.9 ms, the home panda with lights).
  The worst 3 s windows reach 33–35 ms (cheetah, the home panda with lights).
- Board left on the **release** build, normal pet mode (panda, grown-up; at school during
  school hours, as scheduled).

## Notes

- `src/render/draw.cpp`, `src/render/display.cpp` and `src/ui.cpp` now read LVGL private
  headers (`lv_draw_private.h`, `lv_display_private.h`, `lv_obj_event_private.h`). That is
  safe only with the exact `lvgl/lvgl@9.6.0` pin. Recheck these hooks on any LVGL bump
  (the sim pins the same tag). `draw.cpp`/`ui.cpp` fall back to plain LVGL when the
  headers are missing (`__has_include`).
- The board's NVS changed during the runs. Key `8` named all six animals with their
  default names (Frances, Spot, Waddles, Oreo, George, Hank). The panda was aged to
  grown-up (`g` ×6 + `7`), and its party gave gifts 0x07.
- The debug-key hunk in `src/main.cpp` sits next to the other DEBUG_KEYS lines. The
  worktree agents may need a trivial merge there.
