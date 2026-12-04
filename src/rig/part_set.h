// Part-set data model for the pet rig (openspec pet-parts-rig, design D3).
//
// A PartSet is generated per species by tools/cut_parts.py into
// src/art/<species>_parts.{c,h} (never edited by hand). Plain C so the
// generated file can use designated initializers; only <lvgl.h> + libc.
//
// tools/cut_parts.py parses the PartRole enum below to map config role names
// ("pupil_l" -> R_PUPIL_L). Roles are stable ids: append new ones before
// R_COUNT, never renumber.
#pragma once
#include <stdint.h>
#include <lvgl.h>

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
  // reserved: parts-all-animals cuts ears where the art allows
  R_EAR_L, R_EAR_R,
  R_COUNT
} PartRole;

// What a part moves and scales with.
enum { PART_ATTACH_BODY = 0, PART_ATTACH_HEAD = 1 };

// One part. (x, y, w, h) is its rectangle in rig space: the grown-up canvas
// the cut tool produced, in device px, origin top-left. img == NULL means the
// species does not have this role (the rig falls back, design D6).
typedef struct PartDef {
  int16_t x, y, w, h;
  uint8_t attach;                 // PART_ATTACH_BODY / PART_ATTACH_HEAD
  uint8_t ram;                    // 1 = everyday tier, copied into the parts arena (D4)
  const lv_image_dsc_t* img;      // const RGB565A8 descriptor (flash on the ESP32)
} PartDef;

typedef struct PartSet {
  const char* species;
  PartDef parts[R_COUNT];
  int16_t feetX, feetY;           // rig-space bottom-centre of the body
  int16_t neckX, neckY;           // rig-space point the head hangs from
  // Where the feet stand inside the species' sprite box (geom w x h), so the
  // rig stands where the whole-pose sprite stood. -1 = bottom-centre (w/2, h).
  int16_t boxFeetX, boxFeetY;
  int8_t lookL[4], lookR[4];      // measured pupil travel, px: left, right, up, down
  uint32_t ramBytes;              // sum of the ram=1 parts, each padded to PART_ARENA_ALIGN
  uint32_t totalBytes;            // sum of every part's pixel bytes
} PartSet;

// The rig copies RAM-tier parts into the arena at this alignment; the cut tool
// budgets ramBytes with the same rounding.
#define PART_ARENA_ALIGN 4u
#define PART_PADDED_BYTES(n) (((uint32_t)(n) + (PART_ARENA_ALIGN - 1u)) & ~(PART_ARENA_ALIGN - 1u))

#ifdef __cplusplus
}
#endif
