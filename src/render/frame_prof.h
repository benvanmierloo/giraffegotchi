#pragma once
#include <stdint.h>

// Debug-only frame profiler (DEBUG_KEYS builds; a no-op otherwise). Toggled with
// the '0' debug key: while on it prints, every 3 s, where the refresh time goes
// (layout / render / flush), how many areas each refresh draws, the most frequent
// invalidated rectangles and the objects with the most self draw time.
// The hooks are installed on the first toggle, so the plain [rig] frame times of a
// run that never presses '0' are unaffected.
namespace frame_prof {

#ifdef DEBUG_KEYS
void toggle();
void probe();    // '6': cycle the calibration probe (off / 4 x 1x1 / 4 x 40x40 areas a loop)
void dump();     // '9': every hooked object (index, kind, coords, hidden, layer type)
void tick(uint32_t now);
#else
inline void toggle() {}
inline void probe() {}
inline void dump() {}
inline void tick(uint32_t) {}
#endif

}  // namespace frame_prof
