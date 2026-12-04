#pragma once
#include <stdint.h>
#include <lvgl.h>
#include "../pet.h"              // Emotion
#include "../render/sprite.h"    // SpriteBuf (the pose buffer)
#include "../species/species.h"  // SpeciesAnchors

// The ONE seam between the pose writers and whichever drawing path the active
// species uses (openspec pet-parts-rig, design D5). It branches once on
// activeSpecies().parts:
//   - sprite species (parts == nullptr): exactly the old sprite::decode* calls
//     into the pose buffer shown by the pet lv_image;
//   - parts species: the pet rig (src/rig/), which borrows the pose buffer as
//     its parts arena (design D4). No pose PNG is ever decoded for it: any
//     sprite decode would scribble over the arena.
// Nothing outside this module calls sprite::decode* for the pet pose.
namespace pet_view {

// Build the rig objects (once, at boot) under `parent`, right after `petImg`
// (z-order: scene < pet < foreground). `pose` is the pose buffer / parts arena.
void begin(lv_obj_t* parent, SpriteBuf* pose, lv_obj_t* petImg);

// The active species changed (and at boot): place the pet, attach the rig and
// copy the arena (parts species) or detach it and show the sprite image. The
// pose content follows from the next showEmotion().
void onSpeciesChanged();

// Pose writers (exactly one per frame; the Engine / main keep the priority).
void showEmotion(Emotion e);              // the emotion floor
void showIdleFrame(const char* pose);     // idle rotation frame / tic frame
enum class Special : uint8_t { None, Kick1, Kick2 };
void showSpecial(Special s, Emotion e);   // kick bodies; None = back to emotion `e`

// Someone else used the pose buffer (the picker's icons): restore it.
void restoreAfterArena();

// Away (school / grandma): the pet is not drawn at all. Keeps expression,
// proportions and position.
void setVisible(bool visible);
bool visible();

// Where the animations attach (design D9): for a rig species, derived every
// frame from the live head / mouth (they track breathing, lean, proportions);
// for a sprite species, the descriptor's fixed anchors, unchanged.
SpeciesAnchors anchors();

// Per-frame animation cues (design D7), cleared after each tick(). The finger
// keeps priority over any look target; of several targets the highest `prio`
// wins. Ignored by sprite species.
enum : uint8_t { LOOK_DREAM = 1, LOOK_PROP = 2 };
void lookAt(int x, int y, uint8_t prio);   // watch this point with the open pupils
enum class Mouth : uint8_t { Auto, Open, Closed };
void mouthCue(Mouth m);

// Every frame, before lv_timer_handler(): breathing, blink, gaze (rig only).
void tick(uint32_t now, bool touchDown, int tx, int ty);

bool onRig();   // is the active species drawn by the rig?

#ifdef DEBUG_KEYS
// Dev preset (design D10): toggle the spike's baby proportions (600 ms tween).
void toggleBaby(uint32_t now);
// A synthetic finger sweeping the screen for `ms` (frame-time evidence when
// nobody can touch the board): fed to the rig only, never to the LVGL indev.
void sweep(uint32_t now, uint32_t ms);
#endif

#ifdef DEBUG_KEYS
// [rig] frame-time + heap line every 3 s (design D13).
void debugStats(uint32_t now);
#endif

}  // namespace pet_view

// The live head anchor for later changes (speech bubbles, the gift accessory;
// design D9): (x, y) = screen top-centre of the head, halfW = half its drawn
// width; they track breathing, lean and proportions. False when the active
// animal is not on the rig or the pet is hidden: callers use their own placement.
bool petHeadAnchor(int& x, int& y, int& halfW);
