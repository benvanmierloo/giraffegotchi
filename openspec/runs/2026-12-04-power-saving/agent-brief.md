# Brief for every power-saving implementation agent (read fully before starting)

You implement one slice (task groups) of the OpenSpec change `power-saving`. An orchestrator session
dispatches agents one after another and reviews each result. Work autonomously; never ask the user.

## Ground rules
- Repo `/Users/ben/dev/giraffegotchi`, branch **`power-saving`** (already checked out). Never switch
  branches, never push, never touch `main`. Commit locally after each task group you finish,
  conventional-commit style, message ending with the trailer line:
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`
  Never commit `.env` or anything containing its values (WiFi SSID/password, lat/lon).
- Read first: `CLAUDE.md` (invariants: they bite), and `openspec/changes/power-saving/`
  `proposal.md`, `design.md`, `specs/*/spec.md`, `tasks.md`. Work ONLY the groups you are assigned.
- Tick tasks in `tasks.md` as you complete them. Convention:
  - code done and verified as far as possible without eyes/fingers/meter: `- [x]` plus
    ` _(serial/sim-verified; on-device <what> check pending)_`, and add a line to "Morning checks" in
    `openspec/runs/2026-12-04-power-saving/log.md`;
  - tasks that are purely human measurement (USB power meter, a dark room, a finger) stay `- [ ]`
    with a short note of what is prepared.
- When something is ambiguous, pick the option most consistent with design.md, implement it, and append
  `- [power-saving/<group>] <question> — decided for now: <decision>` to "Open questions" in the log.
  If something contradicts the design (not just ambiguous), say so clearly in your report.
- Project rules: user-visible text via `tr()`, Dutch default + English. No coins/shops/currency.
  Tests light: a few `bun native` cases for pure core only. Keep `src/core` hardware-free.
- When the test count changes, update it in CLAUDE.md "Testing" AND in `package.json`'s `help` text.

## Verify every group before committing
1. `bun native` passes. 2. `bun compile` passes; note the firmware size.
3. Board on `/dev/cu.usbserial-140` (flashing approved): `bun upload`, then
   `bun run serial:capture -- --seconds N --reset [--keys "t:c,..."] [--out file]` (time-bounded).
   NEVER run `bun monitor`. Leave the serial port free afterwards; no background wait loops.
   `bun flash` / `uploadfs` no longer exist.
4. Debug builds: `PLATFORMIO_BUILD_FLAGS="-DDEBUG_KEYS -DPOWER_NO_SLEEP" bun upload` (`NO_SLEEP` clashes with an ESP-IDF enum).

## Power-specific hazards (read these)
- **Serial input cannot wake light sleep.** Key-driven checks need `-DPOWER_NO_SLEEP` (with `DEBUG_KEYS`).
  To check the dark path itself, use timer wakes and schedule edges, and read the `[power]` lines.
- **Shift the schedule with build flags, never with the portal.** NEVER join this Mac to the device's
  `ImagiGotchi-XXXX` access point or change this Mac's Wi-Fi (it kills the session). The schedule
  macros in `include/care_config.h` are `#ifndef`-guarded (`CARE_BEDTIME_MIN`, `CARE_WAKE_MIN`,
  `CARE_SCHOOL_START_MIN`, `CARE_SCHOOL_END_MIN`, `CARE_SCHOOL_DAYS`; `TIME_CHECK_MIN` once added), so
  `-D` overrides work. BUT the settings blob (`src/io/settings.*`) may store a schedule that wins over
  the compiled defaults: check how the effective schedule is resolved on this dev board before relying
  on a `-D` shift (the `.env` dev seed should leave it unset). Never leave the board in setup mode.
- **`serial:capture` treats any non-POWERON reset as a crash** (`rst:0x... (` regex) and exits 1. The
  nightly quiet restart (`esp_restart`, SW_CPU_RESET) and a debug forced `abort()` will trip it. Expect
  that and read the log, or extend the tool with a flag (e.g. `--allow-reset`); don't change firmware
  to dodge it.
- **Log every backlight write with its duty** (`[power] backlight N`), including the boot path. Nobody
  sees the screen, so this is how "no flash at boot" and "never lights at night" become checkable.
- **No eyes on the screen.** Use `bun run sim -- --shot` for looks where the sim covers it, and LOOK at
  the PNGs (Read tool).
- Heap is tight (no PSRAM): compare `[heap] setup done` free/largest with the previous run and report it.

## Report back (short)
Tasks done, commits (hashes), firmware size, `[heap] setup done` numbers, tasks left unticked and why,
open questions logged, anything the next agent must know. Update your row in the log's Progress table.
