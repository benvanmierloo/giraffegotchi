#pragma once
#include <stdint.h>
#include <lvgl.h>
#include "../rig/part_set.h"

// Memory match (play-and-games D7, mini-games "Memory match board"): a 4x3 grid of face-down cards,
// six animals doubled and shuffled. A tap turns a card over; a pair stays up with a sparkle; a
// mismatch turns back after 0.8 s (other taps ignored meanwhile). No timer, no way to fail.
// The panel is built on open under the screen (over the scene, under the game shell's close
// control) and deleted on close, like the picker; each animal's face is built lazily when its
// card first turns up, from the part set's flash images (no decode, no arena, no pixel buffer).
// Hardware-free (LVGL only): the desktop simulator builds this file too.
namespace memory_game {

// `sets`: the animals' part sets (all species with a rig); six random ones are picked (or all, if fewer).
void start(lv_obj_t* screen, const PartSet* const* sets, int nSets, uint32_t now, uint32_t seed);
// Per frame: turns a mismatch back. True once the board is complete (and its last pair has been
// admired for a moment).
bool tick(uint32_t now);
void stop();                    // delete the panel
int  pairsFound();
bool complete();
bool active();
#if defined(SIM_DEBUG) || defined(DEBUG_KEYS)
void debugTap(int idx);        // the simulator's scripted taps
void debugSolve(int pairs);    // turn up both cards of the first `pairs` animals
#endif

}  // namespace memory_game
