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
| 1 spike (serial-visible parts) | pending | | |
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

## Morning checks (need eyes, fingers or the USB power meter)
