#pragma once
#include <stdint.h>
#include <lvgl.h>
#include "../pet.h"              // Emotion
#include "../render/sprite.h"    // SpriteBuf (the pose buffer)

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

// Every frame, before lv_timer_handler(): breathing, blink, gaze (rig only).
void tick(uint32_t now, bool touchDown, int tx, int ty);

bool onRig();   // is the active species drawn by the rig?

#ifdef DEBUG_KEYS
// [rig] frame-time + heap line every 3 s (design D13).
void debugStats(uint32_t now);
#endif

}  // namespace pet_view
