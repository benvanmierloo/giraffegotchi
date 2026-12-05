#!/bin/sh
# Headless look-check screenshots (gitignored).
#   bun run sim:shots                 the panda      -> tools/sim/shots/
#   bun run sim:shots <species>       one species    -> tools/sim/shots/<species>/
#   bun run sim:shots all             every cut species (panda in shots/, others in shots/<sp>/)
# Builds the simulator if needed. One PNG per emotion (emotion_<name>.png) plus
# the rig checks (gaze, blink, mouth, baby, tween, away, picker round-trip,
# animations, idle tics).
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
S="$ROOT/tools/sim/build/pet_sim"
SP="${1:-panda}"
if [ "$SP" = "all" ]; then
  for sp in $(sh "$ROOT/tools/sim/run.sh" --list-species); do sh "$0" "$sp"; done
  exit 0
fi
if [ "$SP" = "panda" ]; then OUT="$ROOT/tools/sim/shots"; else OUT="$ROOT/tools/sim/shots/$SP"; fi
mkdir -p "$OUT"
sh "$ROOT/tools/sim/run.sh" --list-emotions > "$OUT/.emotions"   # builds once
q() { "$S" --species "$SP" "$@" > /dev/null; }

for e in $(cat "$OUT/.emotions"); do
  q --shot "$OUT/emotion_$e.png" --emotion "$e" --frames 40
done
rm -f "$OUT/.emotions"

q --shot "$OUT/rest.png"          --frames 40
q --shot "$OUT/eyes_left.png"     --frames 40 --pointer 10,90
q --shot "$OUT/eyes_right.png"    --frames 40 --pointer 310,90
q --shot "$OUT/eyes_up.png"       --frames 40 --pointer 160,0
q --shot "$OUT/eyes_down.png"     --frames 40 --pointer 160,239
q --shot "$OUT/blink_half.png"    --frames 40 --blink 1
q --shot "$OUT/blink_closed.png"  --frames 40 --blink 2
q --shot "$OUT/mouth_touch.png"   --frames 40 --pointer 160,170 --press   # finger on the belly
q --shot "$OUT/press_sky.png"     --frames 40 --pointer 300,30 --press    # off the pet: no mouth
q --shot "$OUT/baby.png"          --frames 40 --baby
q --shot "$OUT/baby_left.png"     --frames 40 --baby --pointer 10,150
q --shot "$OUT/tween_mid.png"     --frames 30 --toggle-at 20
q --shot "$OUT/away.png"          --frames 40 --away
q --shot "$OUT/picker_return.png" --frames 40 --picker-at 20
q --shot "$OUT/picker_faces.png"  --frames 2 --faces                         # every species' face tile
q --shot "$OUT/swap_return.png"   --frames 40 --swap-at 20
q --shot "$OUT/night.png"         --frames 40 --night
q --shot "$OUT/sad_left.png"      --frames 40 --emotion sad --pointer 10,90       # fixed eyes stay, head leans
q --shot "$OUT/sleepy_touch.png"  --frames 40 --emotion sleepy --pointer 160,170 --press   # asleep: no mouth
q --shot "$OUT/baby_sad.png"      --frames 40 --emotion sad --baby      # fixed eyes scale with the head
q --shot "$OUT/baby_sick.png"     --frames 40 --emotion sick --baby     # overlays scale with their part
# Animations on the rig (group 5). Eating and play run under Excited (as on the
# board): the open pupils watch the prop instead of the star eyes.
q --shot "$OUT/eat_drop.png"      --frames 6  --emotion excited --play eat    # ~230 ms: mouth closed, eyes up
q --shot "$OUT/eat_arrive.png"    --frames 12 --emotion excited --play eat    # ~430 ms: mouth opens
q --shot "$OUT/eat_chomp.png"     --frames 17 --emotion excited --play eat    # ~590 ms: a bite closes it
q --shot "$OUT/snack_arrive.png"  --frames 12 --emotion excited --play snack  # the treat (never the meal)
q --shot "$OUT/drink_full.png"    --frames 12 --emotion excited --play drink  # the glass at the mouth, full
q --shot "$OUT/drink_gulp.png"    --frames 25 --emotion excited --play drink  # two gulps down
q --shot "$OUT/kick_roll.png"     --frames 10 --emotion excited --play kick   # ball rolling in, eyes on it
q --shot "$OUT/kick_windup.png"   --frames 31 --emotion excited --play kick   # ~1056 ms: kick1 body
q --shot "$OUT/kick_extend.png"   --frames 36 --emotion excited --play kick   # ~1221 ms: kick2 body
q --shot "$OUT/kick_flight.png"   --frames 55 --emotion excited --play kick   # ball up-right, eyes follow
q --shot "$OUT/daydream.png"      --frames 30 --play dream                    # glance up-right at the bubble (the first daydream)
q --shot "$OUT/daydream_2.png"    --frames 30 --play dream --dream 1          # the next one (cycles; none if the animal has no daydreams)
# Wishes (books-tricks-wishes 4.4): the same thought bubble with the wish picture, centred, never
# clipped; food is the animal's own (the same item FEED drops), the rest are the 40 px wish icons.
for w in food drink play clean meds; do q --shot "$OUT/wish_$w.png" --frames 30 --wish "$w"; done
q --shot "$OUT/idle_glance.png"   --frames 30 --idle happy2
q --shot "$OUT/idle_grin.png"     --frames 30 --idle happy3
q --shot "$OUT/idle_hop.png"      --frames 30 --idle ears_up
q --shot "$OUT/idle_tail.png"     --frames 30 --idle tail_left
q --shot "$OUT/idle_unknown.png"  --frames 30 --idle no_such_pose             # ignored: the rest look
# Tricks (books-tricks-wishes 2.3): the held poses at their key times (ms after the start; the
# rest look is rest.png). Look for: the wink shuts ONE eye, bow shuts both, peekaboo pops up with
# star eyes + the O mouth, the wiggle shows the tongue, the jump's leap stays clear of the top bar.
tk() { q --shot "$OUT/trick_$1_$2.png" --trick "$1" --trick-t "$2"; }
tk wink 100;     tk wink 450;     tk wink 900
tk bow 500;      tk bow 1100
tk peekaboo 450; tk peekaboo 900; tk peekaboo 1100
tk wiggle 100;   tk wiggle 250
tk jump 100;     tk jump 400;     tk jump 700
q --shot "$OUT/trick_bow_excited.png" --emotion excited --trick bow --trick-t 500    # drawn-in eyes shut too
echo "wrote $(ls "$OUT"/*.png | wc -l | tr -d ' ') $SP shots to ${OUT#$ROOT/}/"
