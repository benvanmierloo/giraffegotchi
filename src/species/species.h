#pragma once
#include <stdint.h>

// The Species descriptor: the single source of truth for everything animal-
// specific (AD-11). Pure data — no Arduino/TFT/LVGL headers. Every species is a
// parts animal: its art (parts + props) is compiled in from src/art/.

// On-screen placement + world seams. The footprint is the box (x, y, w, h);
// the rig stands the feet at the part set's boxFeet inside it. horizonY is the
// sky/ground split for this species' world.
struct SpeciesGeometry {
  int w, h;        // footprint dimensions
  int x, y;        // top-left placement on the 320x240 screen
  int horizonY;    // sky/ground split
};

// Screen-coordinate anchors where animations attach.
struct SpeciesAnchors {
  int mouthX, mouthY;      // eat item rest + bubble origin
  int foodDropY;           // eat item start (above the head)
  int sleepX0, sleepY0;    // sleep-Z drift start (by the head)
  int sleepX1, sleepY1;    // sleep-Z drift end (upper-right)
  int dreamCx, dreamCy;    // daydream thought-bubble centre
};

// --- Animation data model (AD-12) — pure data, played by the anim engine ---
// An animation is data: a variable-length frame list (pose names: idle looks
// and tics the pet rig plays, see PetRig::playIdle), a per-frame cadence, a
// layer tag, and (for foreground anims) the anchor it attaches to. Pose-layer
// anims are the single pose writer under the AD-5 priority; foreground-layer
// anims are separate objects and never touch the pet.
enum class AnimLayer : uint8_t { Pose, Foreground };
enum class AnchorRef : uint8_t { None, Mouth, SleepZ, Daydream };

struct AnimSpec {
  const char* const* frames;   // pose names (variable length — never assume 3)
  uint8_t   n;                 // frame count
  uint32_t  cadenceMs;         // per-frame advance interval
  AnimLayer layer;
  AnchorRef anchor;            // foreground only; Pose anims use None
};

struct AnimSet {
  AnimSpec        idle;        // content-state pose rotation (played while Happy), variable length
  const AnimSpec* tics;        // idle tics interjected during the idle state (each variable length)
  uint8_t         ticN;
  // foreground specs (eat / sleep-Z / daydream / play) arrive in Story 2.3
};

// Capability hooks (AD-12 / FR6): signature moves a species opts into. Non-data
// behaviors (kick physics, kite swoop) run only when the active descriptor
// declares them, so they never leak into a data-only animal (FR10).
enum Capability : uint16_t { CAP_NONE = 0, CAP_KITE = 1 << 0, CAP_KICK = 1 << 1 };

// Per-species food (FR11): a const image compiled into the firmware by the cut
// tool (src/art/<species>_props.c, `<SP>_PROP_FOOD`), drawn straight from flash
// at the mouth anchor. img == nullptr (no food art yet) draws nothing; there is
// no borrowed or drawn fallback. The snack is a second FoodItem (`<SP>_PROP_SNACK`,
// a smaller treat that is never the meal). Drink/water is universal (the glass).
struct FoodItem {
  const void* img;      // const lv_image_dsc_t* (species.h stays LVGL-free)
  int w, h;             // image size, px
};

// --- Biome data (AD-15) — the world a species lives in ---
// The biome owns the sky/ground palette TABLE + the scene props (grass, trees,
// stars, ambient fireflies). render/scene reads these; it stays the sole writer
// of the live SKY_COLOR/GROUND_COLOR + phase id (AD-10). No prop array lives in
// scene code any more.
struct SkyColors { uint16_t sky, ground; };
struct Blade   { int16_t x, y, h, amp; uint16_t c; };  // grass blade: pos, height, sway amp, colour
struct Star    { int16_t x, y; };                      // night star
struct TreePos { int16_t x, baseY; };                  // tree trunk base
struct Firefly { int16_t x, y; };                      // firefly home position (drifts around it)

// Biome-specific prop ART that can't be data (acacia vs pine vs coral) is a named
// draw hook the biome opts into — the scene invokes it by pointer, like AD-12's
// capability hooks. The hook draws through the renderer-agnostic DrawCtx helpers
// (render/draw.h: fillRect/fillCircle/fillTriangle/line, screen coords, RGB565);
// species.h stays hardware-free via this forward declaration.
struct DrawCtx;
// A species drawn from parts carries its generated part set (src/rig/part_set.h,
// LVGL); species.h only forward-declares it so it stays hardware-free.
struct PartSet;
typedef void (*TreeDrawFn)(DrawCtx& dc, int x, int baseY);

struct Biome {
  SkyColors palette[8];   // per-phase sky/ground, indexed by SkyPhase (NIGHT..DUSK)
  const Blade*   grass;     uint8_t grassN;
  const Star*    stars;     uint8_t starN;
  const TreePos* trees;     uint8_t treeN;
  TreeDrawFn     treeDraw;  // how to draw one tree (null => this world has no trees)
  const Firefly* fireflies; uint8_t ffN;
};

// The animal's egg (hatch-and-grow D16): pure data, drawn by one function in
// src/ui/egg.cpp (RGB565). base = shell colour, mark = the pattern colour.
enum class EggPattern : uint8_t { Plain, Spots, Patches, Speckles };
struct EggLook { uint16_t base, mark; EggPattern pattern; };

struct Species {
  const char* name;         // internal id + registry key (findSpecies); lowercase ("giraffe")
  const char* displayName;  // the pet's given name, shown in the picker ("george")
  SpeciesGeometry geom;
  SpeciesAnchors  anchors;
  uint16_t        caps;     // OR of Capability flags — the signature moves this species has

  const AnimSet*  anims;
  const Biome*    biome;
  const FoodItem* food;     // its own food (img may be null: no food art yet, nothing drawn)
  const FoodItem* snack;    // its own snack, a treat that is not the meal (same null rule)
  // Props compiled in by the cut tool (src/art/<species>_props.{c,h}); const
  // lv_image_dsc_t* behind const void* so this header stays LVGL-free.
  const void*     ball;     // kick ball, 80x80 (null => the kick plays without a ball)
  const void* const* dreams; uint8_t dreamN;   // daydream wish objects, 64x64 (0 => no daydreams)
  const PartSet*  parts;    // the generated part set: every species is drawn by the pet rig (src/rig/)
  EggLook         egg;      // its own egg (colours + pattern); every animal starts as an egg
};
