#pragma once
// Tricks (play-and-games D9): keyframe tables for a whole-pet motion overlay. Pure data and
// maths (no LVGL, no Arduino), native-tested; the rig applies the pose per part (PetRig::setMotion).
#include <stddef.h>
#include <stdint.h>

namespace play {

enum class Trick : uint8_t { Flip = 0, Dance = 1 };

// One instant of a trick. dx/dy: whole-pet offset in px. angle10: rotation in 0.1 degree
// (clockwise) about the pivot. sx256/sy256: squash/stretch about the pivot (256 = 1.0).
// pivotUp: the pivot sits this many px above the feet (flip: body centre; dance: the feet).
struct TrickPose {
  int16_t dx, dy, angle10, sx256, sy256, pivotUp;
};

// Flip spins the whole pet (needs per-image rotation). When false the flip is the cheap
// variant: a squash/stretch hop with a coin-turn (width pinch), no rotation. Set false if the
// board's frame time during the rotating flip averages over 40 ms (play-and-games 8.1).
constexpr bool FLIP_ROTATES = false;   // measured on the board: rotating flip avg 108-157 ms/frame (> 40 ms), play-and-games 8.1

uint32_t trickDurationMs(Trick t);
// Pose at `t_ms` after the start. Returns false once the trick is over (out = identity).
bool trickPose(Trick t, uint32_t t_ms, TrickPose& out);
// A learned-trick bitmask (core/play.h TRICK_*) -> a random known trick; false if none known.
// `r` is any random number.
bool pickTrick(uint8_t learned, uint32_t r, Trick& out);

}  // namespace play
