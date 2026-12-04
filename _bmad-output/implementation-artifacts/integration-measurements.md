# Integration measurements (hatch-and-grow 8, play-and-games 9), 2026-12-04

Board: CYD, build `-DDEBUG_KEYS` (and `-DLIFE_DEMO` for the hatch walk). Debug keys added: `v` catch round
(synthetic finger sweeps it), `j` memory game auto-solved (`memory_game::debugSolve` now also under DEBUG_KEYS).

## Heap
- `[heap] setup done`: free=104.2 KB, largest8bit=38.9 KB (release: 109.7 KB free).
- Catch, 10 rounds: start 103.3 KB, end 102.0 KB. The first round costs ~0.9 KB once (settles), then flat at
  102.0-102.2 KB; `minfree` 100.1 KB.
- Memory, 10 games: start 103.2 KB, end 102.4 KB (first game ~0.6 KB once, then flat); transient minfree dip to 75.4 KB
  while the 12-card board exists (it is freed again at exit).
- LIFE_DEMO walk (egg to grown-up, 3 captures + a power cycle): `[heap] minute` flat 102.8-103.2 KB free.
- Swap to a fresh egg + naming keypad open: transient ~5 KB lower (97.6 KB), restored after close.

## Trick frame time (`[rig] trick ...`, 7-17 frames per trick)
- Rotating flip: 108-157 ms/frame; cheap flip (`FLIP_ROTATES = false`): 84-104 ms/frame.
- Dance: 96-142 ms/frame. Idle rig is 15-25 ms. So any whole-pet overlay costs ~100 ms/frame; rotation is not the main cost.

## LIFE_DEMO walk
egg (cracks at 33/66/90) -> hatch -> keypad default name -> baby (rate x384) -> kid at day 3 (party, gift 0x01) ->
power cycle: resumed as kid, celebrated 2 -> teen at day 5 (party, gifts 0x03) -> grown-up at day 7 (party, gifts 0x07).
Second/third animals (giraffe, groundhog, flamingo, cheetah, duck) hatched and named by swap.

## Persistence
After a reboot: `[play] panda pts=10 tricks=3` then later `pts=20 tricks=3 best=11`.
