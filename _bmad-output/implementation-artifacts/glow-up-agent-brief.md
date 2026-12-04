# Brief for every glow-up implementation agent (read fully before starting)

You are one of a sequence of agents implementing the 8 OpenSpec glow-up changes overnight, one
slice of task groups at a time. The user (Ben; the project docs call the tester Elliot) is ASLEEP. Work fully autonomously.

## Ground rules
- Repo `/Users/ben/dev/giraffegotchi`, branch **`glow-up`** (already checked out). Never switch branches,
  never push, never touch `main`. Commit locally after each task group you finish, conventional-commit style,
  message ending with the trailer line:
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`
  Never commit `.env` or anything containing its values (WiFi SSID/password, lat/lon).
- **Use the `openspec-apply-change` skill** (Skill tool) for the named change, and work ONLY the task groups
  you are assigned. Read the change's proposal.md, design.md, specs/ and tasks.md first. Read `CLAUDE.md`
  (invariants — they bite). Tick tasks in tasks.md (`- [x]`) as you complete them.
- **Never ask the user anything and never block.** When something is ambiguous, pick the most sensible option
  consistent with the design docs, implement it, and append a line to the "Open questions for the user"
  section of `_bmad-output/implementation-artifacts/glow-up-overnight.md`:
  `- [<change>/<group>] <question> — decided for now: <decision>`.
- Project rules from memory: all user-visible text goes through `tr()` with **Dutch default + English**
  (natural, short, Flemish-friendly Dutch; code comments/docs in English). **No coins, shops, currency.**
  Keep tests light: a few `bun native` cases for pure core logic only, no big suites.
- The proposals sometimes call the panda "mochi"; it is now named **"oreo"** (`displayName` lowercase).

## Verify every group before committing
1. `bun native` passes (pio test -e native).
2. `bun compile` succeeds; note firmware size (app slot is 2 MB until parts-all-animals enlarges it;
   if it gets tight, say so in the log — the plan's `huge_app.csv` step may need pulling forward).
3. On the board (connected at `/dev/cu.usbserial-140`, flashing and erasing NVS are approved):
   `bun upload` (or `bun flash` when `data/` or partitions changed), then
   `bun run serial:capture -- --seconds 40 --reset` (time-bounded; exits non-zero on panic/[lv-assert]/reboot loop).
   With `-DDEBUG_KEYS` builds you can drive state via `--keys "10:f,12:d"`. NEVER run `bun monitor`
   (it never exits). Make sure the serial port is free afterwards.
4. Nobody can see or touch the screen tonight. "Verified on device" = flashes, boots, no crash/assert/reboot
   loop, sane `[heap]` lines, expected serial traces. Once the Mac simulator exists (`tools/sim/`, from
   pet-parts-rig), use its headless screenshot mode and LOOK at the PNGs (Read tool) for visual tasks.
   For tasks whose acceptance truly needs eyes or fingers on the device, tick them but append
   ` _(serial/sim-verified; on-device visual/touch check pending)_` and add a line to "Morning checks" in
   the overnight log.
5. Heap is tight (no PSRAM). Check `[heap] setup done` free/largest values against the previous run and
   note them in your report.

## Hazards
- NEVER join this Mac to the device's `ImagiGotchi-XXXX` access point or change this Mac's WiFi — it kills
  the session. Portal/phone flows are morning checks.
- NEVER leave the board stuck in setup mode / a state that needs touch to leave; use the `.env` dev seed.
- If a group is blocked by something genuinely impossible tonight, implement what you can, leave the
  blocked tasks unticked with a note, log it as an open question, and continue with the next group.
- Leave the tree building and `bun native` green at every commit.

## Report back (keep it short)
Groups/tasks done, commits (hashes), firmware size, `[heap] setup done` numbers, anything left unticked,
open questions you logged, and anything the next agent must know.
Also update the Progress table row for your change in the overnight log.

## Background shells (added 2026-12-04 morning)
- Never leave wait loops behind. Don't poll with `while pgrep -f serial_capture` — the loop's own
  command line contains the pattern, so it matches itself and never ends. Prefer running
  `bun run serial:capture` in the foreground (it is time-bounded) or `run_in_background` with a
  completion notification. Before you report, make sure none of your background shells are still running.
- `bun flash`/`uploadfs`/`prep` no longer exist: `bun upload` ships everything (art is compiled in).
