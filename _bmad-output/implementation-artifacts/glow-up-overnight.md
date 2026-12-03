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

## Open questions for the user

(Append as `- [change/group] question — decision taken for now`.)

## Morning checks (need eyes/fingers on the device)

