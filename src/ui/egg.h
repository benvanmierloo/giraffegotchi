#pragma once
#include <stdint.h>
#include <lvgl.h>
#include "species/species.h"

// The egg screen (openspec hatch-and-grow D6): a procedural egg in the animal's
// own EggLook, standing in the world where the pet would be, plus the hint pill.
// ONE custom-draw object (shell, shadow, pattern, shine, cracks: culled against
// the clip area) and one label, created once at boot and only shown / hidden /
// moved afterwards; no lv_anim (the wobble runs from the loop clock).
// A full-screen transparent overlay owns the touch: a press anywhere is a tap
// on the egg (it also covers the care buttons, which main hides anyway).
// Hardware-free (LVGL only): the desktop simulator builds this file too.
namespace egg {

constexpr int W = 104, H = 128;          // the egg itself
constexpr int CX = 160, CY = 118;        // its centre on the 320x240 screen (stands on the ground)

// Build the overlay (hidden) on `screen`, AFTER the action bar and BEFORE the banner.
void build(lv_obj_t* screen);

// A small egg in its own look (no shadow, no cracks) for the picker's Unstarted / Egg tiles: a custom-draw
// child of `parent` of height `h` (width follows the egg's proportions). `look` must outlive the object
// (speciesAt(i).egg does). The caller positions it.
lv_obj_t* drawIcon(lv_obj_t* parent, const EggLook* look, int h);

lv_obj_t* overlay();                     // the press target: add main's LV_EVENT_PRESSED handler here
void show(const EggLook& look, uint8_t cracks);
void hide();
bool visible();
void setGround(uint16_t c565);           // the ground colour (the shadow is a darker shade of it)
void setCracks(uint8_t level);           // 0..3 (life::crackLevel)
void wobble(uint32_t now);               // a tap: a short decaying side-to-side shake
void relabel();                          // the hint after a language change
void tick(uint32_t now);                 // once per loop while visible

}  // namespace egg
