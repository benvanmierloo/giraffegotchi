// Simulator "app": a flat scene stub (sky + ground) and the real pet rig on
// it, wired the way the firmware will be (pose-buffer-sized arena, feet on the
// species' geom box). main.cpp owns the display, input and the CLI.
#pragma once
#include <stdint.h>
#include "rig/pet_rig.h"

namespace app {

// Scene + rig. `parts_in_ram` copies the RAM tier into a 72,000 B arena (like
// the board's pose buffer); false draws everything from the const data.
bool begin(bool parts_in_ram);
void tick(const RigInput& in);

// Emotions in src/pet.h order. Until pet-parts-rig group 4 adds expressions,
// every emotion shows the base look (a notice is printed once).
int emotionCount();
const char* emotionName(int i);
int emotionByName(const char* name);   // -1 if unknown
void setEmotion(int i);
int emotion();

void setBaby(bool baby, uint32_t now_ms, bool instant);
bool baby();
void setAway(bool away);               // away = the pet is not drawn
bool away();
void setNight(bool night);             // scene stub colours only
bool night();
// Animation hooks for the keys / flags: stubs until pet-parts-rig group 5.
void playEat();
void playKick();
void playDaydream();

// The picker round-trip: something else scribbles over the arena (the picker
// borrows the pose buffer for its icons), then the rig re-copies its parts.
void pickerRoundTrip();
// A species swap away and back: detach (a sprite species takes over and
// scribbles the pose buffer), then attach the part set again.
void swapRoundTrip();

PetRig& rig();
uint32_t arenaBytes();

}  // namespace app
