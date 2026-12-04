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
| pet-parts-rig | groups 1–4 done (cut tool; rig + sim; panda on the rig via `pet_view`, heap gate passed; expressions for all 11 emotions, every panda part cut) | 4819256, 98f7d9d, ab2f7b0, 55cdf24, f645273, 4261da2 | fw 1,540,637 B release (73.5 % of 2 MB); setup done free 75,680 largest 17,396 (was 80,032 / 19,444 before group 3; ~460 B of that is the first slot placement moving into setup, steady state unchanged — see measurements.md); 62 tests; sim `bun run sim:shots` |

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

- [pet-parts-rig/1] The recomposite diff is 31 px, but the task says ≤ 30 — decided for now: accepted. The 7 same-canvas base parts are pixel-identical to the spike, and the spike's own script gives 31 today (its README rounded to "~30").
- [pet-parts-rig/1] `excited`'s open mouth: registration only finds a +1 source px head shift; the nose is *drawn* higher — decided for now: `nudge = [0, 4]` in `tools/parts/panda.toml`, so `mouth_open` lands at (42,72) like the spike.
- [pet-parts-rig/1] Palette: built from `palette_sources = [happy, blink, excited]`. Group 4's sick/sleepy/dirty colours need more sources, which may shift the base parts' colours slightly — decided for now: explicit list; group 4 extends it and re-checks the recomposite.
- [pet-parts-rig/2] Feet: the D9 rule (bottom-centre of `geom`) is (160,194), but the panda sprite visibly stands at about (155–156,191): `data/panda/happy.png` bbox x 18..123, y 8..156 in the 150x160 box at (85,34) — decided for now: the sim uses the D9 rule; group 3 decides when it matches the rig to the sprite on screen.
- [pet-parts-rig/2] Sim keys: tasks.md says `e/E/d/k/f/g`, D12 says `e/E/a/k/f/g/p` — decided for now: both. `a` away, `d` daydream, `p` picker round-trip, plus `n` (night sky stub) and `q` (quit). `d`/`k`/`f` are stubs until group 5.
- [pet-parts-rig/2] Pupil travel: D9 clamps the 3 px travel to the measured patch room, which is 2 px toward the nose / down for the panda (the spike moved both eyes 3 px) — decided for now: per-eye clamp. When looking left, the left pupil moves 3 px and the right one 2 px; the sim shot still reads clearly as looking left.
- [pet-parts-rig/1→4] `tools/cut_parts.py` is narrower than D11 so far: the `region` and `overlay` methods raise "not implemented yet" — decided for now: group 4 (4.1) implements them along with the expression parts.
- [pet-parts-rig/1→4] `variant_body` (kick bodies) is minimal: the opaque pixels minus the reference head, with no neck fill or shoulder outline. A scratch cut put `body_kick1` at y=91 against the base body's 75, so a head bob mid-kick could show a gap under the chin — decided for now: group 4 gives it the base split's neck fill before the kick bodies ship.
- [pet-parts-rig/2] A `CLAUDE.md` Commands line for `cutparts` / `sim` (and the headless shot) was added, then reverted: `CLAUDE.md` belongs to task 3.6 — decided for now: 3.6 adds it. The commands are documented in `docs/development-guide.md` ("Cut parts", "Desktop simulator").
- [pet-parts-rig/3] Feet: D9's bottom-centre rule would put the rig panda 5 px right and 3 px low of where its sprite stood — decided for now: the spec's "same place as the sprite" wins. `tools/parts/panda.toml` `box_feet = [70, 157]` (measured against `data/panda/happy.png`) → `PartSet.boxFeetX/Y`, so the feet are at (155,191); a part set without it uses the bottom-centre. The sim reads the same field.
- [pet-parts-rig/3] Where the `[rig]` stats live — decided for now: `pet_view::debugStats` (DEBUG_KEYS only), so `src/rig/` stays Arduino-free. It logs for sprite species too (`giraffe sprite: ...`), which gives a comparison.
- [pet-parts-rig/4] Cut methods: `region` takes only the dilated base patch plus explicit `extra` boxes (the sad brow), not "everything that differs in the box" — decided for now: the open diff caught the excited mouth and nose and the 1-px outline slivers; explicit boxes are predictable. `overlay` diffs are judged after the downscale with a colour tolerance (`diff_tol` 48) and a 2×2-core filter.
- [pet-parts-rig/4] Sleepy eyes — decided for now: the closed arcs under the sleep mask (the mask covers them); the same rule gives closed eyes to an animal without sleep gear. Fixed eye sets don't blink; Grumpy blinks 1.6× slower, but only pupils blink, so it doesn't show for the panda.
- [pet-parts-rig/4] The sad art has no drawn tear (D6 says "with tear") — decided for now: the droopy eyes + brow + frown + lower head; no new art.
- [pet-parts-rig/4] Heap vs before groups 3–4 (release, panda): setup done free 76,140 vs 80,032, largest 17,396 vs 19,444 — decided for now: accepted (within the spec's 4 KB; the like-for-like `parts = nullptr` gate is equal). 1.6 KB is the rig's static tables; `PetRig::dsc_` could shrink ~0.6 KB if a later change needs it.
- [pet-parts-rig/4] The sleeping panda redraws slowly: parked on Sleepy, `[rig]` shows 48–53 ms avg (Sick 21–28, others 22–28). The sleep Z's drift over the 23 KB flash-tier sleep gear — decided for now: left for 5.3 / 6.2 (move the Z's clear of the gear, or split the gear); no RAM left to promote it (6.4 KB free in the arena).

## Morning checks (need eyes/fingers on the device)

- [kind-care-rules/1b.3] Buttons read ETEN / DRINK / SPELEN / WASSEN (SPELEN + WASSEN in the smaller 12 px font), meters H / D / P / S; no clipped letters. Picker: "kies een dier", "terug", "meer", "wisselen...". (DEBUG_KEYS `L` toggles to English.)
- [kind-care-rules/4-6] Context button (SNACK / PIL / THUIS) and status chip ("Bij oma! Tik op THUIS") placement and legibility; tap SNACK, MEDS, HOME for real; six fast taps no longer kill; pet hidden at grandma's; BOOK hold still opens the picker there. A v1-saved dead animal boots at grandma's (migration code only, not re-tested on the board).
- [kind-care-rules/7] School: on a weekday 08:30 (or DEBUG_KEYS `D` then `S`) the pet hides, "Tot na school!" shows, the context button reads THUIS, and tapping it brings the pet back. Check again at 15:30 that it comes home by itself.
- [kind-care-rules/8] At 20:00 the context button reads BEDJE; tapping it puts the pet to sleep and dims the screen once the finger lifts; the next tap brightens it. If the screen doesn't stay dim, or a snack fires right after BEDJE, that's touch flicker at the right panel edge (fix: a short no-wake window after `lightsOut()`). After a night reboot "still tucked" means the button reads SNOEP, not BEDJE (every boot starts with the 5 min wake window, so the pet isn't asleep at once). Untucked for an hour, the next morning shows the sad (grumpy) pose until a care action.
- [kind-care-rules/9] Pull power for ~1 h in the daytime *outside the school window* (before 08:30, after 15:30 or at the weekend: at school the "Tot na school!" label outranks the 5 s napped message): on boot "Ik heb een dutje gedaan!" shows for 5 s and the needs drop a little, never below 25. Offline (`-DDEBUG_OFFLINE` build): the pet naps after 20 s and a tap wakes it.
- [kind-care-rules/10.2] Let it run through a real school day: `[save] write ... last-seen` every ≤ 5 min, the pet leaves at 08:30 and returns at 15:30.
- [pet-parts-rig/2.2] Desktop sim, interactive (at the Mac): `bun run sim`. Moving the mouse makes the eyes follow, and they come back ~1.5 s after it stops. Holding the button on the belly opens the mouth; held on the sky, it doesn't. `e`/`E` print the emotion (the base look until group 4); `a` hides and shows the pet; `g` tweens baby ↔ grown-up with the feet planted; `p` leaves the panda intact; `q`/Esc quits. Real SDL keypresses were never tested by an agent (the spike couldn't fake them either).
- [pet-parts-rig/3] Panda on the rig: with the panda active, it stands where its old sprite stood, breathes and blinks; the eyes follow a finger anywhere (also on the buttons) and come back ~1.5 s after release; holding the belly opens the mouth (meters unchanged); a tap on the sky doesn't. Swap panda → giraffe → panda (picker) leaves no leftovers; picker open + back leaves the panda intact.
- [pet-parts-rig/4] Expressions on the board (DEBUG_KEYS build: `PLATFORMIO_BUILD_FLAGS=-DDEBUG_KEYS bun upload`, panda active): `e` cycles happy → hungry (half-lid, small o) → sad (droopy + brow, frown, head lower) → excited (star eyes, open mouth, a hop) → sleepy (mask + nightcap) → sick (green face, sweat, wavy mouth) → reading (downcast eyes, book) → thirsty (tired eyes, tongue, sweat) → bored (flat lids, flat mouth) → dirty (smudges, buzzing fly) → grumpy (flat lids + frown) → off. `a` hides the panda and shows it again with the same look. Holding a finger to one side while sad: the eyes stay put, the head leans. Compare with `tools/sim/shots/emotion_*.png`.
