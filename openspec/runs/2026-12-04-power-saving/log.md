# Power-saving run (2026-12-04)

Branch `power-saving` (off `main` 51ab5a0). Local commits only, never pushed.
Orchestrated: one agent per slice, strictly serial on `src/main.cpp` (groups 3 → 4 → 5 → 6).
Brief: `agent-brief.md`.

"Verified" by an agent means: builds, `bun native` green, flashes, boots, expected `[power]`/`[care]`
serial traces, no crash. Nobody saw the screen, touched it or read a power meter: those checks are
listed under "Morning checks".

## Progress

| Slice | Status | Commits | Notes |
|---|---|---|---|
| 1 spike (serial-visible parts) | serial parts done; human parts pending | (orchestrator commits) | `spikes/power-sleep/` + `measurements.md`. Touch: naive arming storms; guarded arming loses the edge, so confirm with `ts.isrWake = true; ts.touched()`. A sleep with a wake already low is rejected (err 259, cause UNDEFINED). Time survives `esp_restart`. The RC clock runs 0.2–0.9 % fast while dark. BOOT via DTR works. `serial_capture --boot/--allow-reset`. 1.1–1.3 left `[ ]` |
| 2 pure core | done | see git log (feat(power): idle machine...) | `power::Idle`, `care::nextEdgeUtc`, stepped-gap test; 120 native tests |
| 3 doze and dim | done (on-device touch checks pending) | see git log (feat(power): doze and dim) | build flag is `-DPOWER_NO_SLEEP` (not `NO_SLEEP`: collides with ESP-IDF rtc.h enum); `[heap] setup done` free=103592 largest8bit=38900; firmware 2,686,181 B |
| 4 going dark and waking | done (touch/meter/look checks pending) | see git log (feat(power): going dark and waking) | dark at one point (`powerDarkPoint`, top of `loop()`), the spike's guarded arming + forced-`isrWake` confirm, rejected sleep = GPIO wake, swallowed wake tap, backlight off first / lit after the first frame (also setup mode). BOOT wakes relight in 154–199 ms. Unattended runs (short `-D` timings): 6.2 min dark with 0 spurious wakes, then a BOOT wake charged the gap like an awake pet (H/T/F −2 each, 91→89, at the 1.5× baby rate); 17 silent `-DPOWER_TEST_TIMER_MS=20000` wakes with no backlight write and flat heap; BOOT 3.5 s hold from dark and after a short wake both show `[boot] hint shown`; `N`,`b` tuck-in → dark 10 s after lights-out; settings mode (`G`) writes backlight 0 then one 255 after its first screen. Release build (no flags): backlight 0, one 255 after the first frame, doze/dim, `[power] dark` ~4 min after boot, a BOOT press at 300 s woke it (`wake boot gap=52963ms`, lit in 157 ms). Board left on this release build. `[heap] setup done` (now logged before the first frame; a new `[heap] first frame` line follows it): DEBUG_KEYS builds 101,636–101,760 free (4 boots), release 107,136, largest8bit=38,900 in all. That is a steady ~1.9 KB below group 3's 103,592 (a debug build), not noise; the first frame is not the cause (release: 107,136 before, 107,404 after). Likely the light-sleep / GPIO driver statics now linked in; not investigated further; heap at each dark entry flat (100,272–100,456). Firmware 2,698,996 B. **A release build now goes dark ~4 min after boot if untouched (expected)**; tap or BOOT wakes it |
| 5 care across dark | pending | | |
| 6 nightly time check | pending | | |
| 7.3 final checks | pending | | |

## Open questions for the user

(Append as `- [power-saving/<group>] question — decided for now: decision`.)

- [power-saving/2] DST: `care::nextEdgeUtc` takes ONE fixed tzOffsetMin (the same as `catchUpWorldMs`; main's `tzOffsetMinutes()` is the current offset, not a POSIX TZ). Across a DST change a computed edge is an hour off — decided for now: accept; main re-reads the offset after every wake and the nightly 03:00 time-check restart refreshes it, so only an edge computed before the change and falling after it is affected (spring: wake a late by up to 1 h on the change night; autumn: early, harmless).
- [power-saving/2] `Pet::update` counts the whole step in which Hunger reached 0 toward the sick-onset timer (it decays first, then counts the step as "empty"). With ≤ 60 s steps the onset is therefore up to 60 s EARLY versus 1 s steps (never late); everything else (needs, poop, weight, sick/away flags, emotion) matches exactly after 6 h. Decided for now: accept and pin the bound in `test_stepped_gap_matches_one_second_steps`; no Pet change.
- [power-saving/1] The RC slow clock runs fast while dark (+0.19 % over 60 s; +0.89 %, +0.51 %, +0.25 % over three 300 s runs; see `measurements.md` section 2). Extrapolated (never measured over hours), that could be minutes per dark night, so edges fire early until the nightly sync. Decided for now: no firmware change; group 6's drift log measures it, and a learned correction (or the 8MD256 clock, which needs a custom sdkconfig) is a follow-up if it is minutes.

- [power-saving/3] `-DNO_SLEEP` breaks the build (ESP-IDF `rtc.h` has an enum constant `NO_SLEEP`) — decided for now: the flag is `-DPOWER_NO_SLEEP` everywhere (code, CLAUDE.md, tasks). Later agents/briefs: use `POWER_NO_SLEEP`.
- [power-saving/3] A Sick pet does not show the doze look — decided for now: doze overrides every mood except Sick.
- [power-saving/3] While dozing `slp.active` is true, so the baby/kid awake-time nap counter and need-request bubbles pause — decided for now: accept.
- [power-saving/3] No separate egg hatch busy state — decided for now: the egg screen is petShown=false and its taps are touches.
- [power-saving/3] `grownups::modal()` (settings confirm) is not busy and may dim — decided for now: accept.
- [power-saving/3] Debug keys count as activity except `Z`, `i`, `l` — decided for now: yes, so keyed sessions don't dim under you.

- [power-saving/4] Does the waking (swallowed) tap end a nap (the clock-unknown nap or a baby's stage nap)? — decided for now: no. The swallowed tap only wakes the screen (spec: "it SHALL NOT touch the pet or start anything"); the next touch ends the nap as before. It still counts as idle activity, and a finger resting after the wake keeps the screen lit.
- [power-saving/4] A sub-threshold press (PENIRQ low, pressure below the library's 300) rejects every sleep: the loop then re-enters dark at loop rate (~50/s) until it lifts — decided for now: accept; no NVS write per lap (the save is on the first dark entry only), the `[power] wake unconfirmed` line is throttled to 1/s with a count. A timer-polled fallback is possible if the morning checks show it.
- [power-saving/4] Lit-wake latency: the wake pass runs dark first (the gap is charged before anything is shown, D7), SLPOUT is sent at the wake so its 120 ms settle overlaps that pass and the full redraw; measured `[power] lit in` 154–199 ms (+ one ~20 ms loop pass) for BOOT wakes — decided for now: fine against the ~250 ms goal; a touch wake adds one pressure read.
- [power-saving/4] INTERIM until group 5: no edge timer is armed, so a dark gap is charged in one `pet.update` under the flags from dark entry. A gap that crosses bedtime, wake time or a school edge is charged wrong (dark at 19:00, tapped at 07:30 = 12.5 h of daytime decay) — decided for now: accept for this commit only; group 5 fixes it (edge wakes + ≤ 60 s steps).
- [power-saving/4 → 5] Notes for group 5: (a) silent re-entry does not save (only the first `enterDark()` writes; later laps rely on `save::tick`, which the modal early returns skip) — D7 says "save, then sleep", so save on each silent re-entry when dirty; (b) the 60 s `updateDayNight` throttle can skip the flag refresh on an edge wake that follows another wake by < 60 s (e.g. unconfirmed at 08:29:30, school start at 08:30:01): force the refresh on every dark wake pass; (c) `lifeMinuteTick` counts one minute per pass, so with the clock unknown the powered-on minutes stop while dark — decided for now: open, group 5 or later.
- [power-saving/4] Developer flag `-DPOWER_TEST_TIMER_MS=N`: a silent timer wake every N ms while dark, for unattended checks of the silent path (not in any release build). Group 5 replaces `darkTimerUs()` with the edge timer.

## Morning checks (need eyes, fingers or the USB power meter)
- [3.1] Bath or a memory game held 5 min with no touch never dims; a real finger touch on a dozing/dimmed screen acts (FEED feeds, dimmed PLAY plays, cuddle wakes).
- [3.2] The Z's and nightcap/mask look right on the real panel; no doze on the egg screen or away.
- [3.3] Dimmed: Z's and grass visibly step slower; a tap restores smooth motion at once.
- [3.4] Naming keypad left open ~2.5 min closes by itself and reopens (still pending) after the next touch.
- [4.0] Power-up in a dark room: no blank-panel flash; the screen lights once with the pet drawn. Settings mode (gear 3 s or BOOT 3 s) lights too.
- [4.1] The RGB LED stays dark (pet and settings mode).
- [4.2] Meter: the dark stage current matches the spike's `w` (light sleep) reading. A tap relights the current scene with no stale-frame flash (no glimpse of the pre-sleep frame, no white/garbled panel).
- [4.3] Touch wake 20/20 on the dark screen; serial `[power] wake touch` each time (an `unconfirmed` line on a real tap = the confirm failed).
- [4.3] Dark-screen tap ON FEED: the screen lights, the pet is NOT fed; the next FEED tap feeds. Same on the pet (no hop, no cuddle) and on BOOK (no picker).
- [4.3] Hold a finger ~5 s on the dark screen: it wakes, nothing acts, no freeze (no interrupt storm), and after lifting the next tap works.
- [4.3] A BOOT press on the dark screen lights it; a BOOT 3 s hold after that shows the settings hint (serial-verified via DTR; check it with the real button).
- [4.3] Never executed yet (no finger unattended): `wake touch`, `wake unconfirmed`, the rejected sleep and the swallow. Tap exactly as the screen goes dark (rejected sleep: it should light at once, `(sleep rejected)` on the `wake touch` line), and rest a very light finger on the dark screen (sub-threshold press: at most one `wake unconfirmed` line per second, the screen stays dark, no freeze).
- [4.4] Tuck in at bedtime: dims at once, dark ~1 min later, a tap relights it with the blanket on.

Spike (group 1): flash it with `pio run -d spikes/power-sleep -t upload`; it starts its dark touch-wake loop 20 s after power-on with no terminal needed. Keys and steps: `spikes/power-sleep/README.md`. Reflash the pet with `bun upload` afterwards. Results go in `openspec/changes/power-saving/measurements.md` (the empty **H** rows):
- [ ] 1.1 Meter on today's firmware: bright idle, dimmed, busy scene, on USB and on the PKCELL module.
- [ ] 1.2 Meter: spike `w` (light sleep), `d` (deep sleep), `b` (bright), `k` (dark awake), on USB and PKCELL. Gives the D1 verdict.
- [ ] 1.2 Tap the dark screen 20 times (spike `w`): 20/20 lit "TOUCH", and every serial `loop confirm` line shows `forced=1` (pass criterion). `first_touched_as_is` should be mostly 0; an occasional 1 is contact bounce, not proof that the library alone is enough.
- [ ] 1.2 Hold a finger about 5 s on the dark screen: `loop held-phase ... pressed_reads>0` (no interrupt storm), then `h` shows normal touch.
- [ ] 1.2 Press BOOT on the dark screen: it lights "BOOT".
- [ ] 1.3 Dark room: is the backlight fully dark during `w` (LEDC duty 0)? If not, try `W` (detached + driven low) and note the D5 fallback.
- [ ] 1.3 Dark room: send `r` (quiet restart) and watch the screen through the restart: any glow at all (bootloader float window)?
- [ ] 1.3 Is there an always-on power LED on the board?
