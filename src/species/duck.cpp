#include "species.h"

// The duck — "waddles". Same 150x160 footprint as the giraffe/flamingo (so it
// reuses the geometry path with no new buffer size). Like every animal it brings
// its OWN food and its OWN biome (a marsh), never the drawn-apple fallback or a
// borrowed world. Signature move is the kick (a ball punt); no kite art, so no
// CAP_KITE.

// --- animation data (pose names resolve from assetFolder /duck) ---
static const char* DK_IDLE[]  = {"happy", "happy2", "happy3"};   // 3-frame idle rotation
static const char* DK_BLINK[] = {"blink"};                       // single-frame blink (n=1)
static const char* DK_EARS[]  = {"ears_up", "ears_down"};
static const char* DK_TAIL[]  = {"tail_left"};
static const AnimSpec DK_TICS[] = {
  { DK_BLINK, 1,  90, AnimLayer::Pose, AnchorRef::None },
  { DK_EARS,  2, 150, AnimLayer::Pose, AnchorRef::None },
  { DK_TAIL,  1, 220, AnimLayer::Pose, AnchorRef::None },
};
static const AnimSet DK_ANIMS = {
  /* idle */ { DK_IDLE, 3, 3500, AnimLayer::Pose, AnchorRef::None },
  /* tics */ DK_TICS, 3,
};

// The duck's own food, decoded from data/duck/food.png. If that sprite isn't on
// the FS yet the eat anim just draws nothing (renderPose fails -> buffer freed ->
// no-op); no crash, no apple fallback.
static const FoodItem DK_FOOD = { "food", 40, 40 };

// The marsh — the duck's biome. Wetland identity distinct from the meadow (bright
// green) and lagoon (turquoise): murky olive-green water for the ground band,
// hazy muted skies, tall cattail reeds, and lots of fireflies (swamps swarm with
// them). No trees (treeDraw=null). All props stay clear of the pet box (x 85..235).
// RGB565 values are plausible-marsh and tunable on device.
static const Blade MRS_REEDS[] = {
  {  6,174,14,3,0x2A66}, { 22,177,12,2,0x2A66}, { 40,173,15,3,0x2A66}, { 58,178,11,2,0x2A66}, { 74,175,13,3,0x2A66},
  {246,173,15,3,0x2A66}, {264,177,12,2,0x2A66}, {284,175,14,3,0x2A66}, {302,178,11,2,0x2A66}, {314,175,13,3,0x2A66},
  { 12,191,16,4,0x4306}, { 34,193,15,3,0x4306}, { 60,191,16,4,0x4306},
  {250,192,16,4,0x4306}, {286,191,15,3,0x4306}, {312,193,16,4,0x4306},
};
static const Star MRS_STARS[] = { {32,52}, {56,84}, {266,98}, {300,60}, {312,90} };
static const Firefly MRS_FF[] = {
  {18,150}, {38,140}, {64,128}, {80,148}, {248,138}, {280,150}, {298,144}, {310,132},
};
static const Biome MARSH = {
  { /* NIGHT     */ {0x08A3, 0x0881},   // dark slate-blue haze, murky water
    /* DAWN      */ {0x3A08, 0x2184},   // muted grey-violet, swamp green
    /* SUNRISE   */ {0xE50F, 0x3A86},   // hazy warm glow over reedy green
    /* MORNING   */ {0xBE76, 0x42E7},   // pale misty green-grey, reed green
    /* DAY       */ {0x8D74, 0x5348},   // soft grey-teal marsh haze, olive water
    /* AFTERNOON */ {0xCE52, 0x4AE7},   // warm hazy sky, olive water
    /* SUNSET    */ {0xD40B, 0x3226},   // muddy orange, dark swamp
    /* DUSK      */ {0x422A, 0x1943} }, // blue-grey, deep murk
  MRS_REEDS, 16,
  MRS_STARS, 5,
  nullptr,   0, nullptr,   // no trees in the marsh (opt out of the tree hook)
  MRS_FF,    8,
};

extern const Species DUCK = {   // `extern` for external linkage (const is internal by default)
  "duck",
  "waddles",
  "/duck",
  /* geom    */ { 150, 160, 85, 34, 165 },   // same footprint as the giraffe (head at top)
  /* anchors */ { 155, 101, 52, 202, 86, 216, 42, 230, 42 },  // copied from flamingo; refine on device
  /* caps    */ CAP_KICK,                     // ball kick; no kite art -> no CAP_KITE
  /* anims   */ &DK_ANIMS,
  /* biome   */ &MARSH,
  /* food    */ &DK_FOOD,
  /* icon    */ "icon",
  /* dreams  */ 1,   // objects/dream1.png
};
