#pragma once
#include <stdint.h>
#include <lvgl.h>
#include "rect.h"

// The sponge bath (play-and-games D3): a candy-yellow sponge that follows the finger anywhere,
// a progress bar under the top bar, and a few soap bubbles rising from the sponge. Scrub travel
// counts only while the finger is inside the pet box. ~500 px of scrubbing completes the bath
// (play_tune::BATH_PX); 30 s without a touch ends it. Hardware-free (LVGL only): the desktop
// simulator builds this file too.
//
// Heap rules: EVERYTHING is created once at boot (one sponge, one bar, 4 bubble objects), all
// hidden; afterwards only moved / shown / hidden. No lv_anim, no per-frame malloc.
namespace bath {

enum class Result : uint8_t { None, Complete, Idle };

void build(lv_obj_t* screen);                   // after the action bar, before the banner
void start(uint32_t now, const Rect& petBox);   // show the sponge + bar, reset the meter
void stop();                                    // hide everything (complete, idle, early exit)
bool active();

// Once per frame while active. `down` + (x, y) = the raw finger. Returns Complete when the
// bar fills (the caller then calls pet.clean() and stop()), Idle on the 30 s timeout.
Result tick(uint32_t now, bool down, int x, int y);

int percent();                                  // 0..100
// Simulator: show a bath at `pct` with the sponge at (sx, sy) and two bubbles rising.
void debugShow(int pct, int sx, int sy, uint32_t now);

}  // namespace bath
