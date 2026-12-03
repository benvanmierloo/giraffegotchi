#include "engine.h"
#include "../ui.h"                 // renderGiraffeToBuffer, TFT_eSprite, draw primitives
#include "../species/registry.h"   // activeSpecies() — specs + anchors from the descriptor
#include "../render/compositor.h"  // Clip + blitKeyed (the one hand-written canvas write)
#include <math.h>                  // sinf (butterfly / bubbles)
#include <stdlib.h>                // malloc/free (food-sprite cache)
#include <stdio.h>                 // snprintf (dream-object pose path)

namespace anim {

void Engine::start(uint32_t now) {
  started_ = now;
  loaded_  = false;   // force the pose to be (re)decoded on the next setPose/forcePose
}

bool Engine::setPose(Emotion e, uint16_t* buf) {
  if (e == emotion_ && loaded_) return false;   // unchanged floor — leave the buffer
  emotion_ = e;
  renderGiraffeToBuffer(buf, e);                // emotion -> pose -> active descriptor folder
  loaded_ = true;
  return true;
}

void Engine::forcePose(Emotion e, uint16_t* buf) {
  emotion_ = e;
  renderGiraffeToBuffer(buf, e);
  loaded_ = true;
}

// Reset the idle rotation + tic timers — called when the pet (re)enters Happy.
// Mirrors the pre-refactor emotion-change reset exactly.
void Engine::enterIdle(uint32_t now) {
  const AnimSet* set = activeSpecies().anims;
  rotIdx_    = 0;
  rotNext_   = now + (set && set->idle.n ? set->idle.cadenceMs : 3500);
  ticActive_ = false;
  ticNext_   = now + 4000;
}

// Advance the idle rotation + tics while Happy. Exactly one pose write per frame,
// by the same priority the pre-refactor loop used: step an active tic > start the
// next tic > advance the face rotation. Plays any frame-count (variable length).
void Engine::tickIdle(uint32_t now, uint16_t* buf) {
  if (emotion_ != Emotion::Happy) return;
  const AnimSet* set = activeSpecies().anims;
  if (!set) return;

  if (ticActive_) {                                   // step through the active tic
    const AnimSpec& t = set->tics[ticKind_];
    if (now >= ticStepNext_) {
      ticIdx_++;
      if (ticIdx_ < t.n) {
        renderPoseToBuffer(buf, t.frames[ticIdx_]);
        ticStepNext_ = now + t.cadenceMs;
      } else {                                        // tic done -> resume the current rotation frame
        ticActive_ = false;
        if (set->idle.n) renderPoseToBuffer(buf, set->idle.frames[rotIdx_]);
        ticNext_ = now + 3500 + (now % 5000);         // 3.5–8.5 s until the next tic
      }
    }
  } else if (set->ticN && now >= ticNext_) {          // start the next tic (cycles kinds)
    ticKind_   = (ticKind_ + 1) % set->ticN;
    ticActive_ = true; ticIdx_ = 0;
    renderPoseToBuffer(buf, set->tics[ticKind_].frames[0]);
    ticStepNext_ = now + set->tics[ticKind_].cadenceMs;
  } else if (set->idle.n && now >= rotNext_) {        // idle face rotation
    rotIdx_ = (rotIdx_ + 1) % set->idle.n;
    renderPoseToBuffer(buf, set->idle.frames[rotIdx_]);
    rotNext_ = now + set->idle.cadenceMs;
  }
}

}  // namespace anim

// ---- Foreground composers: compositor canvas (L9) + legacy direct (Story 2.3) ----
// Moved verbatim from main.cpp; anchors now come from the active descriptor
// (AD-11). Each draws into the given surface only — never the pose buffer (AD-5).

static const int      FOOD_R = 13;
static const uint32_t SLEEP_CYCLE_MS = 2400;
static const int      SLEEP_ZS = 3;

// Cached decode of the active species' food sprite (decoded once per sprite; the
// active-species swap in Epic 4 changes food.sprite, re-triggering the decode).
static uint16_t*      s_foodBuf  = nullptr;
static const FoodItem* s_foodItem = nullptr;   // key on the FoodItem*, not the sprite NAME: two
static int            s_foodW = 0, s_foodH = 0; // species can share the name "food" (pointers pool)

void anim::composeEat(TFT_eSPI& c, int ox, int oy, uint32_t t, Consume kind) {
  const SpeciesAnchors& a = activeSpecies().anchors;
  const bool dropping = t < EAT_DROP_MS;
  int y = a.mouthY;
  if (dropping) {                      // drop into the mouth
    const float p = (float)t / EAT_DROP_MS;
    y = a.foodDropY + (int)((a.mouthY - a.foodDropY) * p);
  }
  const int step = dropping ? -1 : (int)((t - EAT_DROP_MS) / EAT_BITE_MS);  // 0..EAT_BITES-1

  if (kind == Consume::Water) {        // glass drains in gulps (universal, never per-species)
    int fill = dropping ? 100 : 100 - (step + 1) * 100 / EAT_BITES;
    if (fill < 0) fill = 0;
    drawDrink(c, a.mouthX - ox, y - oy, fill);
    return;
  }

  if (activeSpecies().food) return;    // species food sprite is composited separately (composeFood)

  int r = dropping ? FOOD_R : FOOD_R - step * (FOOD_R / EAT_BITES + 1);   // default: drawn apple, shrinks
  if (r < 2) r = 2;
  drawFood(c, a.mouthX - ox, y - oy, r);
}

// Decode the active species' food sprite into the cache (FR11). Called ONCE per
// frame before the render — never from the per-strip composer. Keyed on the
// FoodItem*, not the sprite name (two species can both name it "food").
void anim::prepareFood() {
  const FoodItem* food = activeSpecies().food;
  if (!food || s_foodItem == food) return;
  free(s_foodBuf);
  s_foodBuf = (uint16_t*)malloc((size_t)food->w * food->h * sizeof(uint16_t));
  if (s_foodBuf && !renderPoseToBuffer(s_foodBuf, food->sprite, food->w)) { free(s_foodBuf); s_foodBuf = nullptr; }
  s_foodW = food->w; s_foodH = food->h; s_foodItem = food;
}

// Composite the cached food sprite at the mouth: key-skipped + byte-swapped +
// clipped by compositor::blitKeyed (TFT_eSprite::pushImage has no working
// transparent overload and can run off-bounds — it froze the device). Draws
// nothing unless the cache belongs to the ACTIVE species' food.
void anim::composeFood(const compositor::Clip& k, uint32_t t) {
  const FoodItem* food = activeSpecies().food;
  if (!food || s_foodItem != food || !s_foodBuf) return;
  const SpeciesAnchors& a = activeSpecies().anchors;
  int y = a.mouthY;
  if (t < EAT_DROP_MS) { const float p = (float)t / EAT_DROP_MS; y = a.foodDropY + (int)((a.mouthY - a.foodDropY) * p); }
  compositor::blitKeyed(k, s_foodBuf, s_foodW, s_foodH, a.mouthX - s_foodW / 2, y - s_foodH / 2, s_foodBuf[0]);
}

void anim::composeSleepZ(TFT_eSPI& c, int oy, uint32_t sinceStart) {
  const SpeciesAnchors& a = activeSpecies().anchors;
  c.setTextColor(TFT_NAVY);   // transparent background
  for (int i = 0; i < SLEEP_ZS; i++) {
    const uint32_t ph = (sinceStart + (uint32_t)i * (SLEEP_CYCLE_MS / SLEEP_ZS)) % SLEEP_CYCLE_MS;
    const float p = (float)ph / SLEEP_CYCLE_MS;
    const int x = a.sleepX0 + (int)((a.sleepX1 - a.sleepX0) * p);
    const int y = a.sleepY0 + (int)((a.sleepY1 - a.sleepY0) * p) - oy;
    const int s = 1 + (int)(p * 2.0f);          // grows 1 -> 3 as it rises
    c.setTextSize(s);
    c.setCursor(x, y);
    c.print("Z");
  }
  c.setTextSize(1);   // restore so other text (meters, buttons) is normal
}

// --- Daydream thought bubble: a white vector cloud + a per-species "wish" object
// loaded from <assetFolder>/objects/dream<N>.png. Objects are a fixed square and
// decoded once per (species, icon) into a cache, exactly like the food sprite; a
// missing PNG leaves the buffer null and the whole bubble no-ops (no empty cloud).
static const int DREAM_OBJ = 64;   // dream-object size (px); prep art to this square (== prep_sprite DREAM_PX)

static uint16_t*      s_dreamBuf  = nullptr;
static const Species* s_dreamSp   = nullptr;   // decoded for this (species, icon) pair
static int            s_dreamIcon = -1;

// (Re)decode the wish object for `icon` when the active species or icon changed.
// Prefilled with the magenta key so an object PNG smaller than DREAM_OBJ (or a
// missing/short one) stays transparent rather than showing garbage rows.
static void ensureDreamBuf(int icon) {
  const Species& sp = activeSpecies();
  if (s_dreamSp == &sp && s_dreamIcon == icon) return;   // cached (or known missing: don't retry every frame)
  free(s_dreamBuf); s_dreamBuf = nullptr;
  s_dreamSp = &sp; s_dreamIcon = icon;
  if (sp.dreamN == 0) return;
  const int n = DREAM_OBJ * DREAM_OBJ;
  s_dreamBuf = (uint16_t*)malloc((size_t)n * sizeof(uint16_t));
  if (!s_dreamBuf) return;
  for (int i = 0; i < n; i++) s_dreamBuf[i] = 0xF81F;   // magenta transparency key
  char pose[24];
  snprintf(pose, sizeof(pose), "dream%d", icon + 1);   // prep flattens objects/ -> <folder>/dreamN.png
  if (!renderPoseToBuffer(s_dreamBuf, pose, DREAM_OBJ)) { free(s_dreamBuf); s_dreamBuf = nullptr; }
}

// The white thought cloud (bigger than the old icon bubble). The wish object is
// composited on top separately — canvas vs panel need different transparent blits.
static void drawDreamCloud(TFT_eSPI& c, int x, int y) {
  c.fillCircle(x,      y,      34, TFT_WHITE);        // thought cloud (holds a 64px object)
  c.fillCircle(x - 32, y + 13, 20, TFT_WHITE);
  c.fillCircle(x + 32, y + 13, 20, TFT_WHITE);
  c.fillCircle(x,      y + 22, 20, TFT_WHITE);
  c.fillCircle(x - 42, y + 42,  6, TFT_WHITE);        // connector dots down-left to head
  c.fillCircle(x - 52, y + 52,  3, TFT_WHITE);
}

// Wish object onto the PANEL: pushImage with the magenta key, clipped by whatever
// viewport the caller set (the picker-icon pattern — pushImage on the panel is safe
// and honours the viewport, unlike the frozen sprite overload).
static void blitDreamToPanel(TFT_eSPI& c, int cx, int cy) {
  if (!s_dreamBuf) return;
  const bool sw = c.getSwapBytes();
  c.setSwapBytes(true);
  c.pushImage(cx - DREAM_OBJ / 2, cy - DREAM_OBJ / 2, DREAM_OBJ, DREAM_OBJ, s_dreamBuf, s_dreamBuf[0]);
  c.setSwapBytes(sw);
}

void anim::prepareDaydream(int icon) { ensureDreamBuf(icon); }
// Free the 8 KB wish cache while no bubble is up — it otherwise pins a block in
// the middle of the small post-canvas heap and starves sprite decodes.
void anim::releaseDaydream() {
  free(s_dreamBuf); s_dreamBuf = nullptr;
  s_dreamSp = nullptr; s_dreamIcon = -1;
}
bool anim::daydreamReady(int icon) {
  return s_dreamBuf && s_dreamSp == &activeSpecies() && s_dreamIcon == icon;
}   // once per frame, before render

// In-box part of the bubble (the compositor clips it to the pet box). Pure: draws
// nothing unless the cache already holds THIS species' wish `icon`.
void anim::composeDaydreamBand(TFT_eSPI& c, const compositor::Clip& k, int icon) {
  if (s_dreamSp != &activeSpecies() || s_dreamIcon != icon || !s_dreamBuf) return;  // no art (yet) -> nothing
  const SpeciesAnchors& a = activeSpecies().anchors;
  drawDreamCloud(c, a.dreamCx, a.dreamCy - k.oy);
  compositor::blitKeyed(k, s_dreamBuf, DREAM_OBJ, DREAM_OBJ,
                        a.dreamCx - DREAM_OBJ / 2, a.dreamCy - DREAM_OBJ / 2, s_dreamBuf[0]);
}

// The composited part is clipped to the pet box (y >= spriteY), so the bubble's
// top rows would be cut. Draw the two parts it can't: the open sky to the
// RIGHT of the pet (full height), and the strip ABOVE the box over the pet's
// x-range (below the meter row).
static const int DREAM_TOP_Y = 24;   // just below the meter labels

void anim::composeDaydreamDirect(TFT_eSPI& c, int icon) {
  ensureDreamBuf(icon);              // cached (prepareDaydream ran it pre-render); safe either way
  if (!s_dreamBuf) return;
  const SpeciesAnchors& a = activeSpecies().anchors;
  const int boxR = spriteX() + spriteW();
  c.setViewport(boxR, 0, 320 - boxR, horizonY(), false);            // right of the pet
  drawDreamCloud(c, a.dreamCx, a.dreamCy);
  blitDreamToPanel(c, a.dreamCx, a.dreamCy);
  c.resetViewport();
  c.setViewport(spriteX(), DREAM_TOP_Y, boxR - spriteX(), spriteY() - DREAM_TOP_Y, false);  // above the box
  drawDreamCloud(c, a.dreamCx, a.dreamCy);
  blitDreamToPanel(c, a.dreamCx, a.dreamCy);
  c.resetViewport();
}

void anim::eraseDaydreamDirect(TFT_eSPI& c) {          // erase both direct parts
  const SpeciesAnchors& a = activeSpecies().anchors;
  const int boxR = spriteX() + spriteW();
  restoreBg(c, boxR, a.dreamCy - 36, 320 - boxR, 96);   // right open-sky (re-composited: sun/moon, clouds included)
  restoreBg(c, spriteX(), DREAM_TOP_Y, boxR - spriteX(), spriteY() - DREAM_TOP_Y);  // above-box strip
}

void anim::composeButterfly(TFT_eSPI& c, int oy, uint32_t t, uint32_t period) {
  const SpeciesAnchors& a = activeSpecies().anchors;
  const float ph = (float)t / period * 6.2832f;                     // one loop
  const int x = a.mouthX + (int)(42.0f * sinf(ph));
  const int y = 80       + (int)(26.0f * sinf(ph * 2.0f)) - oy;     // figure-8
  drawButterfly(c, x, y, ((t / 110) & 1));
}

void anim::composeBubbles(TFT_eSPI& c, int oy, uint32_t t) {
  const SpeciesAnchors& a = activeSpecies().anchors;
  for (int i = 0; i < 4; i++) {
    const int bt = (int)t - i * 480;                  // staggered spawn
    if (bt < 0) continue;
    const float life = (float)bt / 1500.0f;
    if (life >= 1.0f) continue;                       // popped / gone
    const int x = a.mouthX + (int)(9.0f * sinf(bt / 180.0f + i));
    const int y = a.mouthY - (int)(54.0f * life) - oy;
    if (life > 0.82f) drawSparkle(c, x, y, 3, TFT_WHITE); // pop
    else              drawBubble(c, x, y, 3 + (i & 1));
  }
}
