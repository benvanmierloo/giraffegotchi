// A still face built from a species' parts (openspec parts-all-animals, design
// D3): the picker tile shows it instead of a decoded icon.png. The head, its
// at-rest ears / crest, the open pupils and the smile, composed like the rig
// draws them at rest, scaled down to fit a square box.
//
// Every image draws straight from the part set's const descriptors (flash on the
// ESP32): no arena, no decode, no pixel buffer. Plain LVGL + libc, so the Mac
// simulator compiles this exact file (its --picker shot).
#pragma once
#include <stdint.h>
#include <lvgl.h>
#include "part_set.h"

// Build the face of `set` into a new transparent, non-clickable box x box
// container under `parent` (the caller positions it). Scaled to fit, never up.
// Returns the container (nullptr for a null set or one without a head).
lv_obj_t* buildFaceIcon(lv_obj_t* parent, const PartSet* set, int32_t box);
