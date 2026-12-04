#pragma once
// Tricks (play-and-games D9): keyframe tables for a whole-pet motion overlay. Pure data and
// maths (no LVGL, no Arduino), native-tested; the rig applies the pose per part (PetRig::setMotion).
//
// Cheap to render on the board (no PSRAM, software LVGL): a pose is HELD until the next key (no
// tweening), every move is whole pixels, and there is no per-part scale or rotation, so the pet's
// images stay plain blits. Each change of pose redraws what it uncovers, so the tables are a
// budget: moving the whole pet (dx/dy) redraws the pet's whole box (~55-65 ms on the board under
// the snow decor), moving the head group redraws only the head (~half). A flip has a few whole-pet
// steps; the dance is head / ears / tail / eyes with one whole-pet beat at the end.
#include <stddef.h>
#include <stdint.h>

namespace play {

enum class Trick : uint8_t { Flip = 0, Dance = 1 };

// TrickPose::flags
enum : uint8_t {
  POSE_EARS   = 1,    // ears / crest at their tic offset (no ears: nothing)
  POSE_TAIL   = 2,    // the tail flick (no tail: nothing)
  POSE_GRIN   = 4,    // the grin for the smile
  POSE_SHUT   = 8,    // eyes squeezed shut (the closed arcs; sets without them keep their eyes)
  POSE_UPSIDE = 16,   // drawn upside down (the one rotated pose of the flip, FLIP_UPSIDE_DOWN)
  POSE_SPARK  = 32,   // cue: a spark burst at the head as this key starts (once per key)
};

// One instant of a trick. dx/dy: whole-pet offset in screen px (negative dy = up). headDx/headDy:
// the head and everything on it, in grown-up px (the rig scales them for a baby); +headDy sinks
// the head into the body (a squash), -headDy stretches. look: the eyes glance -1 left, 1 right.
struct TrickPose {
  int16_t dx, dy, headDx, headDy;
  int8_t look;
  uint8_t flags;
  uint8_t key;   // index of the key this pose comes from (a new key = a pose change)
};

// The flip's apex pose is drawn upside down (a 180 degree turn of each part about the pet's
// centre, nearest-neighbour). It is the trick's one transformed frame: the pose holds still while
// it shows (breathing frozen, eyes shut) so it renders once. False: the apex is a tuck (head sunk,
// eyes shut) instead.
constexpr bool FLIP_UPSIDE_DOWN = true;

uint32_t trickDurationMs(Trick t);
// Pose at `t_ms` after the start. Returns false once the trick is over (out = identity).
bool trickPose(Trick t, uint32_t t_ms, TrickPose& out);
// A learned-trick bitmask (core/play.h TRICK_*) -> a random known trick; false if none known.
// `r` is any random number.
bool pickTrick(uint8_t learned, uint32_t r, Trick& out);

}  // namespace play
