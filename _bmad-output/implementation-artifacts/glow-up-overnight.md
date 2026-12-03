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
| kind-care-rules | groups 1, 1b, 2, 3, 4, 5, 6 done (6.3 skipped: rig not merged; 7-10 pending) | 7eefc78 | Slow needs, meal/snack/weight, context button + status label, lasting sickness, grandma instead of death (prank removed). `bun native` 57 tests; fw 1,316,405 B release (62.8%) of 2 MB; setup done free≈79.8 KB largest 19.4 KB (was 81.0, -1.2 KB from the new button/label) |

## Open questions for the user

(Append as `- [change/group] question — decision taken for now`.)

- [kind-care-rules/1b] SPELEN (56 px) and WASSEN (63 px) don't fit a 60 px care button in Montserrat 14 — decided for now: any button label wider than 54 px drops to Montserrat 12 (`setFittedLabel` in `src/ui.cpp`); candy-redesign's new font/buttons should revisit.
- [kind-care-rules/1b] `UI_DEFAULT_LANG` is a numeric macro (`UI_LANG_NL` 0 / `UI_LANG_EN` 1) in `care_config.h`, not `Lang::NL`, so `-D` overrides work — decided for now: numeric.

- [kind-care-rules/2] Save v2 dropped the `dead` field, but the prank death stays until group 6 — decided for now: `s_dead` is RAM-only (a prank-dead pet is alive again after a reboot or swap; reset to false after every `loadActive`). A migrated v1 `dead=1` becomes the `away` flag, which has no behaviour until group 6 (no animal on the board was dead).
- [kind-care-rules/2] New `Pet` fields (weight, sick, away, tucked, missedBedtime, sickCares, timers) are stored and round-tripped only; the old 20 s `sickTimer_` is untouched until group 5 — decided for now: inert storage, as tasked.

- [kind-care-rules/3] Night pauses the world, so `F` (+1 h) did nothing at night on the board — decided for now: added a DEBUG_KEYS `D` key (force day) that `updateDayNight` honours; the next agent adds `N` the same way via `s_dbgNight`.
- [kind-care-rules/4] Where the context button and status line sit — decided for now: button at x244 y22 72x26 under the meters, status chip centred at y84; placeholders for candy-redesign. BED is not offered yet (group 8).
- [kind-care-rules/5] Sick onset keeps `zeroMs_` at SICK_MS while sick and carries any overshoot of a big step into `sickMs_` — decided for now: so a 1 h `F` step still gives exact 2 h + 24 h timing.
- [kind-care-rules/6] Medicine at grandma's / school is a no-op and `read()` is too while away — decided for now: all actions except `callHome()` need `presence()==Home`; `Presence::School` exists in the enum but nothing returns it until group 7.
- [kind-care-rules/6.3] Skipped: pet-parts-rig is not merged, so the rig substitutions don't apply.

## Morning checks (need eyes/fingers on the device)

- [kind-care-rules/1b.3] Buttons read ETEN / DRINK / SPELEN / WASSEN (SPELEN + WASSEN in the smaller 12 px font), meters H / D / P / S; no clipped letters. Picker: "kies een dier", "terug", "meer", "wisselen...". (DEBUG_KEYS `L` toggles to English.)
- [kind-care-rules/4-6] Context button (SNACK / PIL / THUIS) and status chip ("Bij oma! Tik op THUIS") placement and legibility; tap SNACK, MEDS, HOME for real; six fast taps no longer kill; pet hidden at grandma's; BOOK hold still opens the picker there. A v1-saved dead animal boots at grandma's (migration code only, not re-tested on the board).
