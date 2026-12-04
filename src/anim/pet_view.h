#pragma once
#include "../play/tricks.h"
#include <stdint.h>
#include <lvgl.h>
#include "../pet.h"              // Emotion
#include <stddef.h>
#include "../species/species.h"  // SpeciesAnchors

// The ONE seam between the pose writers and the pet rig (src/rig/; openspec
// pet-parts-rig D5, parts-all-animals D4). Every species is a parts animal: the
// rig copies its everyday parts into the parts arena (one block allocated first
// at boot, never reallocated) and draws the rest from flash.
namespace pet_view {

// Build the rig objects (once, at boot) under `parent` (z-order: scene < pet <
// foreground). `arena` (cap bytes) is the parts arena.
void begin(lv_obj_t* parent, uint8_t* arena, size_t cap);

// The active species changed (and at boot): place the pet, attach the rig and
// copy its everyday parts into the arena. The expression follows from the next
// showEmotion().
void onSpeciesChanged();

// Pose writers (exactly one per frame; the Engine / main keep the priority).
void showEmotion(Emotion e);              // the emotion floor
void showIdleFrame(const char* pose);     // idle rotation frame / tic frame
enum class Special : uint8_t { None, Kick1, Kick2 };
void showSpecial(Special s, Emotion e);   // kick bodies; None = back to emotion `e`

// Away (school / grandma): the pet is not drawn at all. Keeps expression,
// proportions and position.
void setVisible(bool visible);
bool visible();

// Where the animations attach (design D9): derived every frame from the live
// head / mouth (they track breathing, lean, proportions); the descriptor's
// fixed anchors while the rig is hidden or not placed yet.
SpeciesAnchors anchors();

// Per-frame animation cues (design D7), cleared after each tick(). The finger
// keeps priority over any look target; of several targets the highest `prio`
// wins.
enum : uint8_t { LOOK_DREAM = 1, LOOK_PROP = 2 };
void lookAt(int x, int y, uint8_t prio);   // watch this point with the open pupils
enum class Mouth : uint8_t { Auto, Open, Closed };
void mouthCue(Mouth m);

// Every frame, before lv_timer_handler(): breathing, blink, gaze (rig only).
void tick(uint32_t now, bool touchDown, int tx, int ty);

// A small hop (play-and-games 2.3, a tap on the pet): the feet lift ~14 px and land over
// ~380 ms. Moves the rig's feet placement only; no pose write. No-op while hidden.
void hop(uint32_t now);

// A trick (play-and-games 8.2): a whole-pet motion overlay on the rig (flip / dance keyframes,
// play/tricks.cpp), face / blink / gaze keep running; never a pose write. Refused (false) while
// hidden, in game steering, or while another trick runs. A hop is dropped while a trick runs.
bool trick(play::Trick t, uint32_t now);
bool tricking();
// A trick pose asked for a spark burst (play::POSE_SPARK) this tick: true once, with the head's
// top-centre. The caller fires the burst (ui/fx sits above this layer).
bool takeTrickSpark(int& x, int& y);

// Game steering (play-and-games 6.2, catch): while on, the feet stand at (x, y) instead of the
// resting placement (a hop is suppressed). Off restores the rest placement. Feet move only.
void setFeetOverride(bool on, int x, int y);

bool onRig();   // is a part set attached? (always, for a shipped species)

// The life-stage proportions (hatch-and-grow D8, life::stageProfile): body / head /
// eye scales, tweened over tweenMs (0 = instantly, e.g. the hatch and boot).
void setProportions(float body, float head, float eye, uint32_t tweenMs, uint32_t now);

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
