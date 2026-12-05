#pragma once
#include <stdint.h>
#include <lvgl.h>
#include "../pet.h"               // Emotion
#include "../species/species.h"   // AnimSpec / AnimSet (played from the active descriptor)

// --- Foreground animation state (owned by orchestration; the engine shows it) ---
// Foreground effects are LVGL objects created AFTER the pet rig, so they sit in
// front of it and cross the pet's area with no split code. They never touch the
// pet's parts (AD-5). Anchors (mouth / sleep-Z / thought bubble) come from
// pet_view::anchors(): the rig's live head and mouth (the descriptor's fixed
// anchors while the rig is not placed). The animations also tell pet_view what
// the pet should watch (lookAt) and when to chomp (mouthCue).
enum class Consume : uint8_t { Food, Snack, Water };   // the meal / the treat (species art), the glass

// Eat timing — shared: the show* functions use the breakdown, the loop the total.
static const uint32_t EAT_DROP_MS = 450;
static const uint32_t EAT_BITE_MS = 200;
static const int      EAT_BITES   = 3;

struct EatAnim      { bool active = false; uint32_t start = 0; int kind = (int)Consume::Food; };
struct SleepAnim    { bool active = false; uint32_t start = 0; };
// The thought bubble (books-tricks-wishes D8): `what` is the wish it shows (None = daydream `dream`).
// `next` is when the next wish may show; a daydream waits a little longer (main.cpp).
struct BubbleAnim   { bool active = false; uint32_t start = 0; uint32_t next = 8000; Wish what = Wish::None; int dream = 0; };

namespace anim {
// Create the foreground object pool (once, at boot) under `parent`, after the pet.
void buildForeground(lv_obj_t* parent);

// Per-frame: position / show / hide each effect from its state. `active=false`
// hides it. Each is a pure function of (active, elapsed time) + the descriptor.
void showEat(bool active, uint32_t t, Consume kind);      // the species' food / snack image, or the glass, at the mouth
void showSleepZ(bool active, uint32_t sinceStart);        // rising Z's beside the head
bool showThought(bool show, const void* img);             // thought bubble with any const image, centred; false if none (nothing shown)
// A wish's picture (books-tricks-wishes D8/D9): the active species' own food (nullptr without food art:
// no bubble for that wish), else a 40 px wish icon (glass, ball, soap, medicine). None -> nullptr.
const void* wishPicture(Wish w);
void showButterfly(bool active, uint32_t t, uint32_t period);
void showBubbles(bool active, uint32_t t);
void onSpeciesChanged();                                  // hide everything
// The active species' own food image (const lv_image_dsc_t*) + size; nullptr when it has no food art
// (every shipped animal has one): the catch game then drops stars only. Never another animal's food.
const lv_image_dsc_t* foodImage(int* w = nullptr, int* h = nullptr);
}

// The data-driven animation engine (AD-12). Species-agnostic: it plays the
// AnimSpecs of the active descriptor and resolves the single pose writer per
// frame by priority (kick > tic > emotion, AD-5). Every pose write goes through
// anim/pet_view (the pet rig).
namespace anim {

class Engine {
public:
  void start(uint32_t now);                    // (re)start play timers + force a pose redraw

  // Pose floor: show emotion `e`. Writes only when the emotion actually changed
  // (or after a forced repaint); returns true when it wrote. Exactly one pose
  // writer per frame (AD-5).
  bool setPose(Emotion e);

  // Set the emotion and show it unconditionally — used on discrete events
  // (feed/eat-end, kick-end, swap, boot) where the pet must be repainted even if
  // the emotion is unchanged (e.g. a kick pose is showing).
  void forcePose(Emotion e);

  // Idle pose overlays (played while the base emotion is Happy): the content
  // face-rotation + occasional tics, from the active descriptor's AnimSet.
  void enterIdle(uint32_t now);                 // reset rotation + tic timers (on entering Happy)
  void tickIdle(uint32_t now);                  // advance rotation/tics; one writer/frame (AD-5)

  Emotion emotion() const { return emotion_; }

private:
  Emotion  emotion_ = Emotion::Happy;
  bool     loaded_  = false;   // is emotion_ currently showing?
  uint32_t started_ = 0;

  // Idle overlay state — defaults mirror the pre-refactor globals so boot timing
  // is identical (rotation advances immediately, first tic at 5 s).
  int      rotIdx_      = 0;
  uint32_t rotNext_     = 0;
  bool     ticActive_   = false;
  int      ticKind_     = 0;
  int      ticIdx_      = 0;
  uint32_t ticStepNext_ = 0;
  uint32_t ticNext_     = 5000;
};

}  // namespace anim
