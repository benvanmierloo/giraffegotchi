// Part roles of the pet rig (openspec pet-parts-rig, design D3). Pure C, no
// LVGL: src/rig/expression.cpp (native-tested) and part_set.h both use it.
//
// tools/cut_parts.py parses this enum to map config role names
// ("pupil_l" -> R_PUPIL_L). Roles are stable ids: append new ones before
// R_COUNT, never renumber.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef enum PartRole {
  // base: every part set must have these
  R_BODY, R_HEAD, R_PUPIL_L, R_PUPIL_R, R_CLOSED_L, R_CLOSED_R, R_MOUTH_SMILE, R_MOUTH_OPEN,
  // expression eyes (drawn-in eye regions; the pupils hide while one shows)
  R_EYES_STAR_L, R_EYES_STAR_R, R_EYES_SAD_L, R_EYES_SAD_R, R_EYES_HUNGRY_L, R_EYES_HUNGRY_R,
  R_EYES_TIRED_L, R_EYES_TIRED_R, R_EYES_BORED_L, R_EYES_BORED_R, R_EYES_READ_L, R_EYES_READ_R,
  // expression mouths
  R_MOUTH_GRIN, R_MOUTH_FROWN, R_MOUTH_WAVY, R_MOUTH_O, R_MOUTH_TONGUE, R_MOUTH_FLAT,
  // extras / overlays
  R_SWEAT, R_SICK_FACE, R_DIRT_FACE, R_DIRT_BODY, R_FLY, R_BOOK, R_SLEEP_GEAR, R_TAIL,
  // alternative bodies (kick wind-up / kick)
  R_BODY_KICK1, R_BODY_KICK2,
  // appendages (parts-all-animals): ears, a head crest / tuft, and the tail
  // tic's alternative tail (the tail_left pose)
  R_EAR_L, R_EAR_R, R_CREST, R_TAIL_ALT,
  R_COUNT
} PartRole;

#ifdef __cplusplus
}
#endif
