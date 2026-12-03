#include "species.h"

// The panda — "mochi". Same 150x160 footprint as the giraffe/flamingo/duck (so it
// reuses the geometry path with no new buffer size). Like every animal it brings
// its OWN food (a bamboo stalk) and its OWN biome (a bamboo grove), never the
// drawn-apple fallback or a borrowed world. Signature move is the kick (a ball
// punt); no kite art, so no CAP_KITE.

// --- animation data (pose names resolve from assetFolder /panda) ---
static const char* PD_IDLE[]  = {"happy", "happy2", "happy3"};   // 3-frame idle rotation
static const char* PD_BLINK[] = {"blink"};                       // single-frame blink (n=1)
static const char* PD_EARS[]  = {"ears_up", "ears_down"};
static const char* PD_TAIL[]  = {"tail_left"};
static const AnimSpec PD_TICS[] = {
  { PD_BLINK, 1,  90, AnimLayer::Pose, AnchorRef::None },
  { PD_EARS,  2, 150, AnimLayer::Pose, AnchorRef::None },
  { PD_TAIL,  1, 220, AnimLayer::Pose, AnchorRef::None },
};
static const AnimSet PD_ANIMS = {
  /* idle */ { PD_IDLE, 3, 3500, AnimLayer::Pose, AnchorRef::None },
  /* tics */ PD_TICS, 3,
};

// The panda's own food (a bamboo stalk), decoded from data/panda/food.png. If that
// sprite isn't on the FS yet the eat anim just draws nothing (renderPose fails ->
// buffer freed -> no-op); no crash, no apple fallback.
static const FoodItem PD_FOOD = { "food", 40, 40 };

// The bamboo grove — the panda's biome. Distinct from the meadow (bright yellow-
// green) and marsh (olive murk): misty mountain skies (mint mornings, peach-pink
// sunrise, rose sunset), deep mossy-jade ground, tall stiff bamboo stalks that
// barely sway, and a scatter of little pink blossoms in front. No trees
// (treeDraw=null). All props stay clear of the pet box (x 85..235). RGB565 values
// are plausible-grove and tunable on device.
static const Blade GRV_BAMBOO[] = {
  // back row: tall dark bamboo, stiff (amp 1)
  {  8,172,22,1,0x33C6}, { 28,174,19,1,0x33C6}, { 50,171,23,1,0x33C6}, { 72,174,20,1,0x33C6},
  {244,172,21,1,0x33C6}, {266,171,23,1,0x33C6}, {290,174,19,1,0x33C6}, {312,172,22,1,0x33C6},
  // front row: brighter young bamboo
  { 18,186,16,1,0x5D47}, { 40,188,15,1,0x5D47}, { 64,186,17,1,0x5D47},
  {256,187,16,1,0x5D47}, {280,186,17,1,0x5D47}, {304,188,15,1,0x5D47},
  // pink blossoms: short, a little sway
  { 30,196, 5,2,0xFCB7}, { 78,197, 4,2,0xFCB7}, {248,196, 5,2,0xFCB7}, {296,197, 4,2,0xFCB7},
};
static const Star GRV_STARS[] = { {24,48}, {60,80}, {250,40}, {272,92}, {306,62}, {40,110} };
static const Firefly GRV_FF[] = { {22,148}, {58,136}, {78,152}, {252,144}, {288,134}, {312,150} };
static const Biome GROVE = {
  { /* NIGHT     */ {0x0845, 0x0903},   // deep indigo, dark jade
    /* DAWN      */ {0x5A90, 0x1A26},   // lavender mist, shadowed moss
    /* SUNRISE   */ {0xFD56, 0x3327},   // peach-pink glow, moss
    /* MORNING   */ {0xCF3A, 0x3BE8},   // misty mint, fresh moss
    /* DAY       */ {0x861C, 0x4469},   // soft mountain blue, jade
    /* AFTERNOON */ {0xF6F7, 0x4408},   // warm cream haze, jade
    /* SUNSET    */ {0xEBCF, 0x2A86},   // rose-coral, deep moss
    /* DUSK      */ {0x51ED, 0x1184} }, // plum, dark jade
  GRV_BAMBOO, 18,
  GRV_STARS,   6,
  nullptr,     0, nullptr,   // no trees — the bamboo stalks are the grove
  GRV_FF,      6,
};

extern const Species PANDA = {   // `extern` for external linkage (const is internal by default)
  "panda",
  "mochi",
  "/panda",
  /* geom    */ { 150, 160, 85, 34, 165 },   // same footprint as the giraffe; verify vs data/panda/happy.png
  /* anchors */ { 155, 101, 52, 202, 86, 216, 42, 230, 42 },  // copied from duck; refine on device
  /* caps    */ CAP_KICK,                     // ball kick; no kite art -> no CAP_KITE
  /* anims   */ &PD_ANIMS,
  /* biome   */ &GROVE,
  /* food    */ &PD_FOOD,
  /* icon    */ "icon",
  /* dreams  */ 3,   // objects/dream1..3.png
};
