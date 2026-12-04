#pragma once
#include <lvgl.h>

// The transparent pet hit object (play-and-games D1): one clickable object over the pet's
// box, above the pet and foreground, below the controls (so a button overlapping the pet
// box still wins). It only forwards the press / pressing / release edges with the
// pointer position; main.cpp classifies them (rub, tap) with play::TravelMeter.
// Hardware-free (LVGL only). Created once; moved / shown / hidden afterwards.
namespace pethit {

enum Edge : uint8_t { PRESS, PRESSING, RELEASE };
typedef void (*EdgeFn)(Edge edge, int x, int y);

void build(lv_obj_t* parent, EdgeFn cb);   // after the foreground effects, before the controls
void setBox(int x, int y, int w, int h);   // re-sized on a species swap
void enable(bool on);                      // hidden = touches fall through to the scene

}  // namespace pethit
