#pragma once
#include <stdint.h>

// Simple axis-aligned rect with a hit-test (shared by ui.h and ui/actionbar.h;
// no LVGL dependency so the pure helpers and the simulator can use it).
struct Rect {
  int16_t x, y, w, h;
  bool contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};
