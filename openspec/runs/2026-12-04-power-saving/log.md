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
| 3 doze and dim | pending | | |
| 4 going dark and waking | pending | | |
| 5 care across dark | pending | | |
| 6 nightly time check | pending | | |
| 7.3 final checks | pending | | |

## Open questions for the user

(Append as `- [power-saving/<group>] question — decided for now: decision`.)

- [power-saving/2] DST: `care::nextEdgeUtc` takes ONE fixed tzOffsetMin (the same as `catchUpWorldMs`; main's `tzOffsetMinutes()` is the current offset, not a POSIX TZ). Across a DST change a computed edge is an hour off — decided for now: accept; main re-reads the offset after every wake and the nightly 03:00 time-check restart refreshes it, so only an edge computed before the change and falling after it is affected (spring: wake a late by up to 1 h on the change night; autumn: early, harmless).
- [power-saving/2] `Pet::update` counts the whole step in which Hunger reached 0 toward the sick-onset timer (it decays first, then counts the step as "empty"). With ≤ 60 s steps the onset is therefore up to 60 s EARLY versus 1 s steps (never late); everything else (needs, poop, weight, sick/away flags, emotion) matches exactly after 6 h. Decided for now: accept and pin the bound in `test_stepped_gap_matches_one_second_steps`; no Pet change.
- [power-saving/1] The RC slow clock runs fast while dark (+0.19 % over 60 s; +0.89 %, +0.51 %, +0.25 % over three 300 s runs; see `measurements.md` section 2). Extrapolated (never measured over hours), that could be minutes per dark night, so edges fire early until the nightly sync. Decided for now: no firmware change; group 6's drift log measures it, and a learned correction (or the 8MD256 clock, which needs a custom sdkconfig) is a follow-up if it is minutes.

## Morning checks (need eyes, fingers or the USB power meter)

Spike (group 1): flash it with `pio run -d spikes/power-sleep -t upload`; it starts its dark touch-wake loop 20 s after power-on with no terminal needed. Keys and steps: `spikes/power-sleep/README.md`. Reflash the pet with `bun upload` afterwards. Results go in `openspec/changes/power-saving/measurements.md` (the empty **H** rows):
- [ ] 1.1 Meter on today's firmware: bright idle, dimmed, busy scene, on USB and on the PKCELL module.
- [ ] 1.2 Meter: spike `w` (light sleep), `d` (deep sleep), `b` (bright), `k` (dark awake), on USB and PKCELL. Gives the D1 verdict.
- [ ] 1.2 Tap the dark screen 20 times (spike `w`): 20/20 lit "TOUCH", and every serial `loop confirm` line shows `forced=1` (pass criterion). `first_touched_as_is` should be mostly 0; an occasional 1 is contact bounce, not proof that the library alone is enough.
- [ ] 1.2 Hold a finger about 5 s on the dark screen: `loop held-phase ... pressed_reads>0` (no interrupt storm), then `h` shows normal touch.
- [ ] 1.2 Press BOOT on the dark screen: it lights "BOOT".
- [ ] 1.3 Dark room: is the backlight fully dark during `w` (LEDC duty 0)? If not, try `W` (detached + driven low) and note the D5 fallback.
- [ ] 1.3 Dark room: send `r` (quiet restart) and watch the screen through the restart: any glow at all (bootloader float window)?
- [ ] 1.3 Is there an always-on power LED on the board?
