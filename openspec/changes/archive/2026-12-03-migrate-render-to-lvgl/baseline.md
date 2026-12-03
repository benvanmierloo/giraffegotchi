# Baseline: compositor build (`c0568d5`) — measured 2026-12-03

Device: CYD ESP32-2432S028R (no PSRAM), active species panda, phase NIGHT.
Measured with a temporary instrumented build of `c0568d5` (`[BASE]` serial logs,
`k` over serial triggers the kick); instrumentation reverted, not committed.

## Firmware size (`pio run -e esp32dev`)

| Metric | Value |
|---|---|
| firmware (flash used) | **1,115,497 B** of 1,310,720 B app slot (85.1%) |
| static RAM | 106,616 B (32.5%) |

Note: design.md quotes 1,128,784 B (an older build); the measured figure above is authoritative.

## Heap (`free` / `largest8bit` / `minfree`)

| Point | free | largest8bit | minfree |
|---|---|---|---|
| before compositor canvas (pose buf already allocated) | 176,928 | 63,476 | — |
| after 48 KB canvas | 127,448 | 17,396 | — |
| **WiFi connected** (inside `syncTime`) | **74,012** | **14,324** | 68,620 |
| setup done (`[comp] setup done`, WiFi already OFF) | 93,404 | 16,372 | — |
| after a kick play | 93,140 | 16,372 | **54,892** |

`syncTime()` turns WiFi off after NTP, so the `[comp] setup done` line is a WiFi-off figure.
**Baseline `largest8bit` (16,372) is already below the D7 gate's 24 KB threshold.**

## Loop period

| Mode | avg | max |
|---|---|---|
| idle (500 loops, includes the 10 ms `delay`) | 26–27 ms | 63–72 ms |
| **kick play** (57 frames) | **42.2 ms** | **73 ms** |

---

# Spike results (task group 2) — LVGL 9.6.0, measured 2026-12-03

Spike: `spike/main.cpp`, `env:lvgl_spike` (`no_ota.csv`), panda assets. Busy scene =
24 swaying grass blades + a cloud crossing behind the pet + an 80x80 RGB565A8 ball
rotating and travelling across the pet box, all continuously, WiFi connected.
Frame time = `LV_EVENT_REFR_START..REFR_READY` (render + flush), averaged per 5 s.

## Frame time: what it took

| Build | busy avg | busy max | no rotation avg | no ball avg |
|---|---|---|---|---|
| first cut (`-Os`, backdrop draws all 72 blade lines per redraw area) | ~185 ms | ~265 ms | ~125 ms | ~75 ms |
| + backdrop culls blades against `layer->_clip_area` | 43–50 ms | 85–103 ms | ~29 ms | ~19–24 ms |
| **+ `-O2` (`build_unflags = -Os`)** | **33–37 ms** | 50–77 ms | ~22 ms | — |

Lessons for group 3+: the backdrop draw callback **must** cull every primitive against
the layer clip area (LVGL calls it once per invalidated area per 24-row chunk), and the
firmware should build at `-O2`. Ball antialias on/off made no measurable difference.

## Heap (free / largest8bit / minfree)

| Point | free | largest8bit | minfree |
|---|---|---|---|
| boot | 244,160 | 110,580 | — |
| after 72,000 B RGB565A8 pose buffer (allocated first, succeeded) | 170,428 | 38,900 | — |
| LVGL + display + 320x24 draw buf + 19,200 B ball + scene built | 128,744 | 38,900 | 120,160 |
| **WiFi connected** | **69,308–71,820** | **9,204–13,812** | 66,784 |
| busy scene, WiFi on (steady) | 71,412 | 13,812 | 58,376 |
| picker arena (6 icons into pose buf) | 71,412 (unchanged) | 13,812 | — |
| food decode/free churn x6 (during each) | 66,516 | 9,204 | — |
| **WiFi off** (what the real firmware does after NTP) | **105,488** | **15,860** | 58,628 |

## D7 gate table

| Gate metric | Threshold | Result | Verdict |
|---|---|---|---|
| Projected firmware size | ≤ 80% of 2 MB (1,677,722 B) | spike 1,245,785 B at `-O2`; LVGL links ~160 KB (`-Os`). Projection: baseline 1,115,497 + ~200 KB LVGL + `-O2` growth (~+3%) ≈ **1.35–1.45 MB (65–70%)** | **PASS** |
| Free heap ≥ 40 KB, every point | ≥ 40 KB | min point 66,516 (WiFi on, during churn); `minfree` low-water 58,376 | **PASS** |
| Largest free 8-bit block ≥ 24 KB | ≥ 24 KB | **13,812 with WiFi on (9,204 transient), 15,860 WiFi off** | **FAIL → ACCEPTED by user (2026-12-03)**: the compositor baseline also fails it (14,324 WiFi on, 16,372 off); bar is "no worse than baseline". |
| Busy frame time ≤ 40 ms | ≤ 40 ms | **33–37 ms avg** after cull + `-O2` (max 50–77 ms). Baseline compositor kick loop: 42.2 avg / 73 max | **PASS (avg)** |
| Colors, alpha, no flicker | visual pass | user watched all three stages on device | **PASS (user, 2026-12-03)** |

Notes:
- Contiguous-block risk: the largest runtime allocation is the 64x64 RGB565A8 dream
  object (12,288 B) against a 13.8 KB (WiFi on) / 15.9 KB (WiFi off) largest block.
  Same margin class as the baseline (8 KB dream vs 16 KB block).
- LVGL 9.6 has an image **color-key style** (`lv_obj_set_style_image_colorkey`), which
  design D3 assumed was gone (it was written against 9.4). It is a fallback that keeps the
  pose buffer RGB565 (48 KB instead of 72 KB). The 72 KB block allocated fine at boot, so
  it isn't needed yet.

**Gate outcome: GO** (user, 2026-12-03). Busy-scene refresh rate ≈ 22–25 fps (33 ms LVGL refresh period caps it at ~30).
