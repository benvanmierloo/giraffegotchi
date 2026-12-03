# Glow-up overnight run (2026-12-04)

Branch `glow-up` (off `main` 48c3d22). Local commits only, never pushed.
Order: kind-care-rules → pet-parts-rig → first-time-setup → parts-all-animals →
candy-redesign → hatch-and-grow → play-and-games → grove-and-rooms.
Each change is archived once it builds, passes `bun native` and boots cleanly on the board.

"On-device verified" overnight means only: flashes, boots, no `[lv-assert]`/panic/reboot loop
in the serial capture (`bun run serial:capture -- --seconds N --reset [--keys ...]`), sane `[heap]`.
Nobody saw the screen or touched it. Touch/visual checks are listed under "Morning checks".

## Progress

| Change | Status | Last commit | Notes |
|---|---|---|---|
| kind-care-rules | groups 1, 1b, 2 done (3-10 pending) | 9d86b5c | v1→v2 save migrated on the board, all 6 animals' stats kept (verified vs an NVS dump); `bun native` 50 tests; fw 1,313,793 B release (62.6%) / 1,336,953 B DEBUG_KEYS, of 2 MB; setup done free≈81.0 KB largest 19.4 KB (baseline 81.1/19.4) |

## Open questions for the user

(Append as `- [change/group] question — decision taken for now`.)

- [kind-care-rules/1b] SPELEN (56 px) and WASSEN (63 px) don't fit a 60 px care button in Montserrat 14 — decided for now: any button label wider than 54 px drops to Montserrat 12 (`setFittedLabel` in `src/ui.cpp`); candy-redesign's new font/buttons should revisit.
- [kind-care-rules/1b] `UI_DEFAULT_LANG` is a numeric macro (`UI_LANG_NL` 0 / `UI_LANG_EN` 1) in `care_config.h`, not `Lang::NL`, so `-D` overrides work — decided for now: numeric.

- [kind-care-rules/2] Save v2 dropped the `dead` field, but the prank death stays until group 6 — decided for now: `s_dead` is RAM-only (a prank-dead pet is alive again after a reboot or swap; reset to false after every `loadActive`). A migrated v1 `dead=1` becomes the `away` flag, which has no behaviour until group 6 (no animal on the board was dead).
- [kind-care-rules/2] New `Pet` fields (weight, sick, away, tucked, missedBedtime, sickCares, timers) are stored and round-tripped only; the old 20 s `sickTimer_` is untouched until group 5 — decided for now: inert storage, as tasked.

## Morning checks (need eyes/fingers on the device)

- [kind-care-rules/1b.3] Buttons read ETEN / DRINK / SPELEN / WASSEN (SPELEN + WASSEN in the smaller 12 px font), meters H / D / P / S; no clipped letters. Picker: "kies een dier", "terug", "meer", "wisselen...". (DEBUG_KEYS `L` toggles to English.)

