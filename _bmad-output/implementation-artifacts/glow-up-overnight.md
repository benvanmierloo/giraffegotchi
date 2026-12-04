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
| kind-care-rules | all groups done (6.3/8.3 n/a: rig lands later), archived (2026-12-04-kind-care-rules) | 933bd01 | + school mode (1/4 clock, call home early), bedtime/lights out/grumpy morning, boot catch-up + heartbeat + offline nap. `bun native` 60 tests; fw 1,319,541 B release (62.9%) of 2 MB; setup done free≈80.0 KB largest 19.4 KB (unchanged) |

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
- [kind-care-rules/7] `S` (force school) is a DEBUG_KEYS toggle that `updateDayNight` honours like `D`/`N`; without NTP there is never school — decided for now: as designed (D7).
- [kind-care-rules/8] A boot whose first clock input is *day* also clears a restored `tucked`/`missedBedtime` (the night they belong to is over), and the morning edge clears `tucked` too — decided for now: kinder than the design's "level only" (a device off across wake time is never grumpy); a boot at night keeps both (the "reboot after tuck-in" scenario).
- [kind-care-rules/8] Lights out dims when the BED tap is *released* (touchRead re-wakes the screen on every poll while the finger is down) — decided for now: dim on release; DEBUG_KEYS `b` tucks in + dims at once.
- [kind-care-rules/8] Bedtime grace does not count while the pet is at grandma's — decided for now: nothing to tuck in there.
- [kind-care-rules/9] Every boot with NTP writes the save once right after the catch-up (fresh last-seen), and an offline boot overwrites a stored last-seen with 0 at once — decided for now: so a quick reset never re-applies the same gap and an offline run is never double-counted later.
- [kind-care-rules/9] The "I napped" message shows whenever a *valid* last-seen is ≥ 15 min old, even if the walk counted 0 world time (an outage that was all night) — decided for now: follows the spec wording ("off for at least 15 minutes").
- [kind-care-rules/9] After a power cut during school hours the napped message is hidden behind "Tot na school!" (school outranks it in the status label) — decided for now: school wins; should the napped message show first?
- [kind-care-rules/9] Offline-fallback check needs a build without WiFi — decided for now: added a dev flag `-DDEBUG_OFFLINE` (skips `syncTime()`, naps after 20 s instead of 2 h); `.env` and the Mac's WiFi untouched.

## Morning checks (need eyes/fingers on the device)

- [kind-care-rules/1b.3] Buttons read ETEN / DRINK / SPELEN / WASSEN (SPELEN + WASSEN in the smaller 12 px font), meters H / D / P / S; no clipped letters. Picker: "kies een dier", "terug", "meer", "wisselen...". (DEBUG_KEYS `L` toggles to English.)
- [kind-care-rules/4-6] Context button (SNACK / PIL / THUIS) and status chip ("Bij oma! Tik op THUIS") placement and legibility; tap SNACK, MEDS, HOME for real; six fast taps no longer kill; pet hidden at grandma's; BOOK hold still opens the picker there. A v1-saved dead animal boots at grandma's (migration code only, not re-tested on the board).
- [kind-care-rules/7] School: on a weekday 08:30 (or DEBUG_KEYS `D` then `S`) the pet hides, "Tot na school!" shows, the context button reads THUIS, and tapping it brings the pet back. Check again at 15:30 that it comes home by itself.
- [kind-care-rules/8] At 20:00 the context button reads BEDJE; tapping it puts the pet to sleep and dims the screen once the finger lifts; the next tap brightens it. If the screen doesn't stay dim, or a snack fires right after BEDJE, that's touch flicker at the right panel edge (fix: a short no-wake window after `lightsOut()`). After a night reboot "still tucked" means the button reads SNOEP, not BEDJE (every boot starts with the 5 min wake window, so the pet isn't asleep at once). Untucked for an hour, the next morning shows the sad (grumpy) pose until a care action.
- [kind-care-rules/9] Pull power for ~1 h in the daytime *outside the school window* (before 08:30, after 15:30 or at the weekend: at school the "Tot na school!" label outranks the 5 s napped message): on boot "Ik heb een dutje gedaan!" shows for 5 s and the needs drop a little, never below 25. Offline (`-DDEBUG_OFFLINE` build): the pet naps after 20 s and a tap wakes it.
- [kind-care-rules/10.2] Let it run through a real school day: `[save] write ... last-seen` every ≤ 5 min, the pet leaves at 08:30 and returns at 15:30.
