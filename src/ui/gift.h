#pragma once
#include <stdint.h>
#include <lvgl.h>

// The worn gift accessory (openspec hatch-and-grow D9): ONE custom-draw object above the
// pet, drawn procedurally (no art: six tiny shapes, zero flash) at the rig's live head
// anchor, scaled by the head's half-width so it follows breathing, lean and the stage's
// head proportions. Created once at boot; afterwards only moved / resized / shown / hidden
// (no lv_anim: the pop-on runs from the loop clock). Hardware-free (LVGL only): the
// desktop simulator builds this file too.
namespace gift {

typedef bool (*HeadAnchorFn)(int& x, int& y, int& halfW);

// After the pet (the object draws in front of it), before the particles.
void build(lv_obj_t* parent);
void setHeadAnchor(HeadAnchorFn fn);

// Wear this life::GIFT_* bit (0 = nothing). `pop` plays the 350 ms pop-on from `now`.
void wear(uint8_t giftBit, uint32_t now, bool pop);
uint8_t worn();

// Once per loop after the rig's tick (it moved the head): reposition; hidden while the
// pet is not on screen (no anchor) or nothing is worn.
void tick(uint32_t now);

}  // namespace gift
