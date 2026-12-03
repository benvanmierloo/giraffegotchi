#pragma once
#include <TFT_eSPI.h>
#include "pet.h"
#include "core/sky.h"        // SkyPhase enum + pure solar/phase math (native-tested)
#include "species/registry.h" // active-species descriptor (geometry accessors below)
#include "render/compositor.h"  // compositor::Clip (scene layers)

// Savanna scene (RGB565). Sky above the horizon, golden ground below. The
// giraffe sprites use a magenta key for the WHOLE background, so the runtime
// sky/ground show through behind the giraffe — both are swapped live by the
// day/night cycle (setSkyPhase). BG_COLOR aliases the sky for meter labels.
extern uint16_t SKY_COLOR;
extern uint16_t GROUND_COLOR;
#define BG_COLOR     SKY_COLOR

// Render-side day/night state (SkyPhase + the pure math live in core/sky.h).
void setSkyPhase(SkyPhase p);                      // apply the sky/ground colours
SkyPhase currentSkyPhase();

// setCelestial stores the sun/moon screen position (from celestialPos); the
// scenery pass latches it + marks it dirty, the compositor draws it (L2, behind
// clouds, trees and the pet).
void setCelestial(int cx, int cy, bool isSun);

// Active-species geometry (AD-11) — read from the descriptor at runtime, so a
// swap re-sizes placement, buffers and seams together. These replace the old
// compile-time GIRAFFE_* / HORIZON_Y / BAND_H constants; no giraffe geometry
// literal remains in code. The pet box (spriteX/Y/W/H) is re-composited every
// frame by the compositor (render/compositor). boxL/boxR are the sprite's x-edges.
inline int spriteW()  { return activeSpecies().geom.w; }
inline int spriteH()  { return activeSpecies().geom.h; }
inline int spriteX()  { return activeSpecies().geom.x; }
inline int spriteY()  { return activeSpecies().geom.y; }
inline int horizonY() { return activeSpecies().geom.horizonY; }
inline int bandH()    { return activeSpecies().geom.h; }
inline int boxL()     { return activeSpecies().geom.x; }
inline int boxR()     { return activeSpecies().geom.x + activeSpecies().geom.w; }

// Simple axis-aligned rect with a hit-test, used for the touch feed zone.
struct Rect {
  int16_t x, y, w, h;
  bool contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

// Touch hit-zones (screen coords, landscape 320x240) — a row across the bottom.
extern const Rect FEED_BTN;
extern const Rect DRINK_BTN;
extern const Rect PLAY_BTN;
extern const Rect CLEAN_BTN;
extern const Rect BOOK_BTN;

// Scene: full composited repaint, and the legacy-eraser bridge (restoreBg renders
// the rect through the compositor immediately — sky, props, movers AND the pet).
void drawScene(TFT_eSPI& tft);
void restoreBg(TFT_eSPI& tft, int x, int y, int w, int h);
void uiSetPhase(uint32_t now);      // set the breeze phase before animateScenery
void animateScenery(TFT_eSPI& tft); // advance grass/clouds/birds/sun/critters + mark dirty (draws nothing)

// Compositor scene layers L0..L7 (sky/ground, stars, sun/moon, trees, clouds,
// birds, critters, poop+grass) for one rect — registered with the compositor.
void drawSceneLayers(TFT_eSPI& c, const compositor::Clip& k);

void drawGiraffe(TFT_eSPI& tft, Emotion emotion);
bool renderGiraffeToBuffer(uint16_t* dst, Emotion emotion);  // decode into the active spriteW()*spriteH() buffer
bool renderSpriteToBuffer(uint16_t* dst, const char* path, int w = -1);  // decode a w-wide sprite PNG by path (w<0 => active width)
bool renderPoseToBuffer(uint16_t* dst, const char* pose, int w = -1);    // decode a pose sprite for the active species (w<0 => active width)

// Top row of four care meters, and the bottom row of five action buttons.
void drawMeters(TFT_eSPI& tft, uint8_t hunger, uint8_t thirst, uint8_t fun, uint8_t hygiene);
void drawButtons(TFT_eSPI& tft);

// Set the poop count (drawn by the compositor's poop layer; slots marked dirty).
void drawPoops(TFT_eSPI& tft, uint8_t count);

// Action-animation primitives.
void drawFood(TFT_eSPI& tft, int x, int y, int r);              // eating: apple
void drawDrink(TFT_eSPI& tft, int cx, int cy, int fillPct);     // drinking: glass of water
void drawBall(TFT_eSPI& tft, int x, int y, int r);             // playing: bouncing ball
void drawSparkle(TFT_eSPI& tft, int x, int y, int s, uint16_t color);  // cleaning: twinkle
void drawButterfly(TFT_eSPI& c, int x, int y, bool flapOpen);  // play: fluttering butterfly
void drawBubble(TFT_eSPI& c, int x, int y, int r);             // play: rising soap bubble
void drawKite(TFT_eSPI& c, int x, int y, int tailPhase);       // play: swooping kite
