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

## Trick frame time after the rework (248d886), 2026-12-04

Board: grown-up panda at home (`S` `S` `D`), snow decor on (12-04), DEBUG_KEYS, profiler off. Same key
script before and after: `Q` (hop alone, new key) x2, then `t` alternating flip / dance. "loop" = the
`[rig] trick` line's ms/frame (trick time / loop iterations, the number used above); "render" = refreshes
that drew while the trick ran (avg / max). The loop figure gets diluted by loops that draw nothing, so
both are given.

| motion | before: loop / render avg / render max | after: loop / render avg / render max |
|---|---|---|
| flip | 92-112 / 75-76 / 87-96 | 30-36 / 29-32 / 62-70 (at ~72 s after reset: 47 / 42 / 84) |
| dance | 106-130 / 89-110 / 99-123 | 30-34 / 30-32 / 60-69 (at ~48 s after reset: 43-46 / 40-42 / 80-81) |
| hop (unchanged) | 58-69 / 53-67 / 65-70 | 50-57 / 52-53 / 61-65 |

The over-40 runs reproduce at the same script times after reset (the dance at ~48 s, the flip at ~72 s),
in every capture of the script that reached them; there the idle renders between poses are 40-50 ms instead of 25-30, so
something else in the scene is busy then. Cause not identified.

Root cause, in two parts:
- **Per-part transforms (~20-35 ms a frame).** `setMotion` re-set pivot / scale / rotation on all 16 slots
  every frame; LVGL's software transform path redraws each part through it (the image cache is off).
  Per-frame scale alone (the non-rotating flip) took the same slow path as rotation.
- **Moving the pet at all (~45 ms a frame under snow).** Any whole-pet move redraws everything behind its
  box (the hop, no transforms: render 53-67 ms; decor off: 39-40; decor + scenery off: 36-39). Moving only
  the head is barely cheaper (~45-60 ms for the frame it changes; the head is two thirds of the pet).
- A latent ordering in `PetRig::show()` that the new upside-down pose exposed: un-turning reset the pivot
  before the rotation, so each part swung about its corner for one frame (the landing frame measured 126 ms
  on an intermediate build; 54 ms after the fix). The old flip ended at a full turn, so it rarely hit it.

The fix: tricks are held poses (a few per trick, no tween), whole-pixel offsets of the pet and the head
group, the rig's ear tic / tail flick / grin / shut eyes, no per-frame scale. So a pose costs one expensive
frame and the frames in between cost what idle costs. Per-render trace (flip, after): the pose-change
frames are 47-70 ms, every other frame 11-35 ms. The flip keeps one transformed pose (upside down at the
top, nearest-neighbour, 61-70 ms once) and two whole-pet steps; the dance has one small jump at the end.
Sim-checked: grown-up and baby panda, duck (crest, no ears), baby flamingo, the grown-up with its tiara
(the gift hides for the upside-down pose: `PetRig::anchors` is false then).

## LIFE_DEMO walk
egg (cracks at 33/66/90) -> hatch -> keypad default name -> baby (rate x384) -> kid at day 3 (party, gift 0x01) ->
power cycle: resumed as kid, celebrated 2 -> teen at day 5 (party, gifts 0x03) -> grown-up at day 7 (party, gifts 0x07).
Second/third animals (giraffe, groundhog, flamingo, cheetah, duck) hatched and named by swap.

## Persistence
After a reboot: `[play] panda pts=10 tricks=3` then later `pts=20 tricks=3 best=11`.
