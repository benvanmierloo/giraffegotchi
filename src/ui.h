#pragma once
#include <lvgl.h>
#include "pet.h"
#include "core/sky.h"          // SkyPhase enum + pure solar/phase math (native-tested)
#include "species/registry.h"  // active-species descriptor (geometry accessors below)
#include "render/draw.h"       // DrawCtx + primitives
#include "core/text.h"         // tr(): NL/EN string table

// The scene is an LVGL object tree (design D4), created ONCE at boot and only
// moved / shown / invalidated afterwards. Back to front (spec "Layered scene
// order"): sky+ground+stars layer, sun/moon, trees layer, clouds, birds,
// critters, poop, grass layer — then (created by main/anim) the pet image and
// the foreground effects — then the controls.

// Live sky/ground colours for the current phase, from the active biome palette.
extern uint16_t SKY_COLOR;
extern uint16_t GROUND_COLOR;

void setSkyPhase(SkyPhase p);   // restyle from the biome palette + invalidate the scene
SkyPhase currentSkyPhase();
void setCelestial(int cx, int cy, bool isSun);   // sun/moon centre (moved in animateScenery)

// Active-species geometry (AD-11) — read from the descriptor at runtime.
inline int spriteW()  { return activeSpecies().geom.w; }
inline int spriteH()  { return activeSpecies().geom.h; }
inline int spriteX()  { return activeSpecies().geom.x; }
inline int spriteY()  { return activeSpecies().geom.y; }
inline int horizonY() { return activeSpecies().geom.horizonY; }

// Simple axis-aligned rect with a hit-test.
struct Rect {
  int16_t x, y, w, h;
  bool contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

namespace ui {

// --- scene ---
void buildScene(lv_obj_t* screen);   // sceneRoot + every layer/mover up to the grass
lv_obj_t* sceneRoot();               // parent for the pet + foreground (hidden while the picker is up)
void onSpeciesChanged();             // re-latch per-biome state + repaint (after a swap)
void repaint();                      // invalidate the whole scene (phase change, swap)
void setPhase(uint32_t now);         // breeze phase for grass/clouds/birds/critters
void animateScenery();               // move movers / sway grass (LVGL redraws what changed)
void setPoops(uint8_t count);

// --- controls (D6) ---
enum Btn { BTN_FEED, BTN_DRINK, BTN_PLAY, BTN_CLEAN, BTN_BOOK, BTN_COUNT };
extern const Rect BOOK_HIT;          // BOOK's generous hit container (x256..320, y182..240)
void buildControls(lv_obj_t* screen);
lv_obj_t* button(Btn b);             // the clickable object (BOOK: its hit container)
lv_obj_t* buttonLabel(Btn b);        // its text label (nullptr for BOOK)
lv_obj_t* ctxButton();               // placeholder context button (HOME / MEDS / BED / SNACK), upper right
void setContext(TextId id);          // its label (core/text TextId::Ctx*); remembered for relabel()
void setStatus(TextId id);           // centred status line (TextId::Msg*); TextId::Count hides it
void relabel();                      // re-apply tr() to every table-backed label (after setLanguage)
void setMeters(uint8_t hunger, uint8_t thirst, uint8_t fun, uint8_t hygiene);

}  // namespace ui

// --- procedural art shared by scene + foreground (screen coords, DrawCtx) ---
void drawAcaciaTree(DrawCtx& dc, int x, int baseY);           // giraffe biome tree hook
void drawApple(DrawCtx& dc, int x, int y, int r);              // eat fallback (species with no food sprite)
void drawDrink(DrawCtx& dc, int cx, int cy, int fillPct);      // drink: glass of water
void drawSparkle(DrawCtx& dc, int x, int y, int s, uint16_t color);
void drawButterfly(DrawCtx& dc, int x, int y, bool flapOpen);
void drawBubble(DrawCtx& dc, int x, int y, int r);
void drawKite(DrawCtx& dc, int x, int y, int tailPhase);
void drawZ(DrawCtx& dc, int x, int y, int s, uint16_t color);  // sleep Z, s = 1..3
