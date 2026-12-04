#pragma once
#include <stdint.h>
#include <lvgl.h>
#include "rect.h"

// Bedtime (play-and-games D4): a quilted blanket and a lamp. The blanket is dragged onto the
// pet (or tapped, and it slides on by itself); the lamp tap lays it if needed and calls back,
// so main.cpp can tuck the pet in (pet.tuckIn() + lights out). While the pet sleeps after a
// tuck-in the blanket stays drawn over it (showSleeping). Hardware-free (LVGL only): the
// desktop simulator builds this file too.
//
// Heap rules: EVERYTHING is created once at boot (one blanket, one lamp), hidden; afterwards
// only moved / sized / shown / hidden. No lv_anim: the 300 ms slide is stepped by tick().
namespace bedtime {

typedef void (*LampFn)();

void build(lv_obj_t* screen, LampFn onLamp);   // after the bath objects, before the egg screen
void open(uint32_t now, const Rect& petBox);   // show the blanket (folded, to the side) + the lamp
void close();                                  // hide both (the pet is not tucked in)
bool isOpen();
bool laid();                                   // the blanket is on the pet
// The blanket stays drawn over a pet that sleeps after a tuck-in. on = false hides it (awake).
void showSleeping(bool on, const Rect& petBox);
bool sleepingShown();
void tick(uint32_t now);                       // once per frame: the slide onto the pet

// Simulator: the open scene (lay = blanket already on the pet).
void debugShow(const Rect& petBox, bool lay);

}  // namespace bedtime
