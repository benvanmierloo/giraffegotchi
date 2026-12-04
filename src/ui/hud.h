#pragma once
#include <stdint.h>
#include <lvgl.h>

// Candy top bar (openspec candy-redesign D4): a rounded cream/navy strip over
// the sky (top corners off-screen, 26 px visible) with the pet's name, age and
// an optional badge on the left, and four heart meters (need icon + 4 hearts)
// on the right. The meters have a FIXED position, so a long name or a badge only
// ever shrinks the left cluster. Hardware-free (LVGL only): the simulator builds
// this file too. Everything is created once in build(); afterwards only text,
// image sources and translate_y change.
namespace hud {

constexpr int HEIGHT = 26;   // visible height; chrome-free scene area starts below it

// Build the bar on `screen`, after the scene (so it draws over it).
void build(lv_obj_t* screen);

void setName(const char* name);    // LONG_DOT: shrinks first, never pushes the meters
void setAge(const char* age);      // null / empty hides it (hatch-and-grow fills it)
void setVisible(bool visible);     // the whole bar (the egg screen hides it)
void setBadge(const char* badge);  // null / empty hides it; a sun-coloured pill ("school")

// Hunger, thirst, fun, hygiene (0-100). Hearts = ceil(v / 25) (core/hearts.h);
// a need under `lowThreshold` makes its icon hop (never red). Cheap when unchanged.
void setNeeds(const uint8_t v[4], uint8_t lowThreshold);

// The low-need hop, driven by the loop's clock (no lv_anim: no per-effect heap).
void tick(uint32_t now);

}  // namespace hud
