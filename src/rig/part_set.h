// Part-set data model for the pet rig (openspec pet-parts-rig, design D3).
//
// A PartSet is generated per species by tools/cut_parts.py into
// src/art/<species>_parts.{c,h} (never edited by hand). Plain C so the
// generated file can use designated initializers; only <lvgl.h> + libc.
//
// The PartRole ids live in part_role.h (LVGL-free, so the pure expression
// table compiles in env:native).
#pragma once
#include <stdint.h>
#include <lvgl.h>
#include "part_role.h"

#ifdef __cplusplus
extern "C" {
#endif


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
  // Appendages (ears, crest, tail; parts-all-animals D1b). Appended, so older
  // generated sets leave them 0.
  int8_t ticDx, ticDy;            // offset during its tic (ear tic / tail flick), px; 0,0 = the rig's default
  uint8_t atRest;                 // 1 = drawn at rest (cut out of the base pose); 0 = shown only by its tic
} PartDef;

// A colour tint over the skin parts (LVGL image recolor). opa 0 = none.
typedef struct PartRecolor {
  uint32_t rgb;                   // 0xRRGGBB
  uint8_t opa;                    // 0..255
} PartRecolor;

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
  // parts-all-animals (appended; 0 = the old behaviour):
  int8_t leanPx;                  // head lean toward the gaze, px (0 = the rig's 2)
  PartRecolor sickRecolor;        // Sick tints body, head and appendages (opa 0 = the sick_face overlay only)
} PartSet;

// The rig copies RAM-tier parts into the arena at this alignment; the cut tool
// budgets ramBytes with the same rounding.
#define PART_ARENA_ALIGN 4u
#define PART_PADDED_BYTES(n) (((uint32_t)(n) + (PART_ARENA_ALIGN - 1u)) & ~(PART_ARENA_ALIGN - 1u))

#ifdef __cplusplus
}
#endif
