#include "engine.h"
#include "pet_view.h"          // the one pose-write seam (the rig)
#include "../ui.h"                 // art primitives + geometry accessors
#include "../ui/drink.h"            // the drink glass
#include "../ui/icons.h"            // the 40 px wish pictures
#include "../species/registry.h"   // activeSpecies() — specs + anchors from the descriptor
#include <math.h>
#include <stdio.h>

namespace anim {

void Engine::start(uint32_t now) {
  started_ = now;
  loaded_  = false;   // force the pose to be (re)decoded on the next setPose/forcePose
}

bool Engine::setPose(Emotion e) {
  if (e == emotion_ && loaded_) return false;   // unchanged floor — leave the pet as is
  emotion_ = e;
  pet_view::showEmotion(e);                     // the rig's expression for e
  loaded_ = true;
  return true;
}

void Engine::forcePose(Emotion e) {
  emotion_ = e;
  pet_view::showEmotion(e);
  loaded_ = true;
}

// Reset the idle rotation + tic timers — called when the pet (re)enters Happy.
void Engine::enterIdle(uint32_t now) {
  const AnimSet* set = activeSpecies().anims;
  rotIdx_    = 0;
  rotNext_   = now + (set && set->idle.n ? set->idle.cadenceMs : 3500);
  ticActive_ = false;
  ticNext_   = now + 4000;
}

// Advance the idle rotation + tics while Happy. Exactly one pose write per frame:
// step an active tic > start the next tic > advance the face rotation.
void Engine::tickIdle(uint32_t now) {
  if (emotion_ != Emotion::Happy) return;
  const AnimSet* set = activeSpecies().anims;
  if (!set) return;

  if (ticActive_) {                                   // step through the active tic
    const AnimSpec& t = set->tics[ticKind_];
    if ((int32_t)(now - ticStepNext_) >= 0) {        // wrap-safe deadlines (millis() wraps after 49.7 days)
      ticIdx_++;
      if (ticIdx_ < t.n) {
        pet_view::showIdleFrame(t.frames[ticIdx_]);
        ticStepNext_ = now + t.cadenceMs;
      } else {                                        // tic done -> resume the current rotation frame
        ticActive_ = false;
        if (set->idle.n) pet_view::showIdleFrame(set->idle.frames[rotIdx_]);
        ticNext_ = now + 3500 + (now % 5000);         // 3.5–8.5 s until the next tic
      }
    }
  } else if (set->ticN && (int32_t)(now - ticNext_) >= 0) {   // start the next tic (cycles kinds)
    ticKind_   = (ticKind_ + 1) % set->ticN;
    ticActive_ = true; ticIdx_ = 0;
    pet_view::showIdleFrame(set->tics[ticKind_].frames[0]);
    ticStepNext_ = now + set->tics[ticKind_].cadenceMs;
  } else if (set->idle.n && (int32_t)(now - rotNext_) >= 0) {   // idle face rotation
    rotIdx_ = (rotIdx_ + 1) % set->idle.n;
    pet_view::showIdleFrame(set->idle.frames[rotIdx_]);
    rotNext_ = now + set->idle.cadenceMs;
  }
}

}  // namespace anim

// ---------------------------------------------------------------- foreground pool
namespace {

const uint32_t SLEEP_CYCLE_MS = 2400;
const uint32_t SLEEP_STEP_MS = 100;
const int      SLEEP_ZS = 3;
const int      BUBBLES = 4;

// Food: the active species' const image, drawn straight from flash (no buffer,
// no decode). s_foodSrc is what the lv_image currently shows.
lv_obj_t*   s_foodImg;
const void* s_foodSrc = nullptr;
lv_obj_t* s_glass;     int s_glassFill = -1;
// The sleep Z's share ONE object spanning their path: a frame where any Z moved
// invalidates one small area instead of up to six (old + new per Z). Measured on
// the board: the per-area redraw overhead of six areas cost ~20 ms a frame.
lv_obj_t* s_zBox; int s_zX[SLEEP_ZS], s_zY[SLEEP_ZS], s_zSize[SLEEP_ZS] = {0};
lv_obj_t* s_thought;   lv_obj_t* s_thoughtImg;
lv_obj_t* s_fly;       bool s_flyFlap = false;
lv_obj_t* s_bub[BUBBLES]; int s_bubKind[BUBBLES] = {0};   // r (3/4) or -3 (pop sparkle)

const void* s_thoughtSrc = nullptr;   // the picture the thought bubble shows (const image in flash)

lv_area_t coords(lv_event_t* e) {
  lv_area_t a;
  lv_obj_get_coords(static_cast<lv_obj_t*>(lv_event_get_target(e)), &a);
  return a;
}

// Object boxes: glass 20x26 centred; Z 16x22
// top-left; thought cloud 110x92 anchored (+56,+35); butterfly 31x20 (+15,+9);
// bubble 9x9 centred.
void glassDraw(lv_event_t* e) { DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e); drawDrink(dc, a.x1 + 10, a.y1 + 13, s_glassFill); }
void zDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e);
  for (int i = 0; i < SLEEP_ZS; i++) drawZ(dc, a.x1 + s_zX[i], a.y1 + s_zY[i], s_zSize[i], 0x000F);
}
void thoughtDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e);
  const int x = a.x1 + 56, y = a.y1 + 35;
  draw::fillCircle(dc, x,      y,      34, 0xFFFF);   // thought cloud (holds up to a 64 px picture)
  draw::fillCircle(dc, x - 32, y + 13, 20, 0xFFFF);
  draw::fillCircle(dc, x + 32, y + 13, 20, 0xFFFF);
  draw::fillCircle(dc, x,      y + 22, 20, 0xFFFF);
  draw::fillCircle(dc, x - 42, y + 42,  6, 0xFFFF);   // connector dots down-left to the head
  draw::fillCircle(dc, x - 52, y + 52,  3, 0xFFFF);
}
void flyDraw(lv_event_t* e) { DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e); drawButterfly(dc, a.x1 + 15, a.y1 + 9, s_flyFlap); }
void bubDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e);
  const int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (s_bubKind[i] < 0) drawSparkle(dc, a.x1 + 4, a.y1 + 4, 3, 0xFFFF);   // pop
  else                  drawBubble(dc, a.x1 + 4, a.y1 + 4, s_bubKind[i]);
}

void moveTo(lv_obj_t* o, int x, int y) {
  if (lv_obj_get_x(o) != x || lv_obj_get_y(o) != y) lv_obj_set_pos(o, x, y);
}

// Point an lv_image at a const image (or nothing) only when it changes.
void setSrc(lv_obj_t* img, const void*& cur, const void* src) {
  if (src == cur) return;
  cur = src;
  lv_image_set_src(img, src);
}

}  // namespace

namespace anim {

void buildForeground(lv_obj_t* parent) {
  s_foodImg = lv_image_create(parent);
  draw::show(s_foodImg, false);
  s_glass = draw::obj(parent, 0, 0, 20, 26, glassDraw);  draw::show(s_glass, false);
  s_zBox = draw::obj(parent, 0, 0, 16, 22, zDraw);
  draw::show(s_zBox, false);
  s_thought = draw::obj(parent, 0, 0, 110, 92, thoughtDraw);
  s_thoughtImg = lv_image_create(s_thought);   // placed from the picture's own size (showThought)
  draw::show(s_thought, false);
  s_fly = draw::obj(parent, 0, 0, 31, 20, flyDraw);  draw::show(s_fly, false);
  for (int i = 0; i < BUBBLES; i++) {
    s_bub[i] = draw::obj(parent, 0, 0, 9, 9);
    lv_obj_add_event_cb(s_bub[i], bubDraw, LV_EVENT_DRAW_MAIN, (void*)(intptr_t)i);
    draw::show(s_bub[i], false);
  }
}

const lv_image_dsc_t* foodImage(int* w, int* h) {
  const FoodItem* fi = activeSpecies().food;
  if (!fi || !fi->img) return nullptr;
  if (w) *w = fi->w;
  if (h) *h = fi->h;
  return (const lv_image_dsc_t*)fi->img;
}

void showEat(bool active, uint32_t t, Consume kind) {
  const bool water = active && kind == Consume::Water;
  const bool food  = active && kind != Consume::Water;
  int y = 0, step = 0;
  const SpeciesAnchors a = pet_view::anchors();   // live mouth on the rig
  if (active) {
    const bool dropping = t < EAT_DROP_MS;
    y = a.mouthY;
    if (dropping) y = a.foodDropY + (int)((a.mouthY - a.foodDropY) * ((float)t / EAT_DROP_MS));
    step = dropping ? -1 : (int)((t - EAT_DROP_MS) / EAT_BITE_MS);   // 0..EAT_BITES-1
    // Rig (design D7): watch the item come down; the mouth opens as it
    // arrives, then opens and closes once per bite.
    pet_view::lookAt(a.mouthX, y, pet_view::LOOK_PROP);
    if (dropping) pet_view::mouthCue(t * 10 >= EAT_DROP_MS * 6 ? pet_view::Mouth::Open : pet_view::Mouth::Closed);
    else pet_view::mouthCue((t - EAT_DROP_MS) % EAT_BITE_MS < EAT_BITE_MS / 2 ? pet_view::Mouth::Open
                                                                               : pet_view::Mouth::Closed);
  }
  const int mx = a.mouthX;

  // Water: the glass drains in gulps (universal, never per-species).
  if (water) {
    int fill = step < 0 ? 100 : 100 - (step + 1) * 100 / EAT_BITES;
    if (fill < 0) fill = 0;
    moveTo(s_glass, mx - 10, y - 13);
    if (fill != s_glassFill) { s_glassFill = fill; lv_obj_invalidate(s_glass); }
  }
  draw::show(s_glass, water);

  // Food / snack: the species' own image from flash. No art (img null) draws
  // nothing; the eat animation still runs (no borrowed or drawn fallback).
  const FoodItem* fi = kind == Consume::Snack ? activeSpecies().snack : activeSpecies().food;
  const bool showFood = food && fi && fi->img;
  if (showFood) {
    setSrc(s_foodImg, s_foodSrc, fi->img);
    moveTo(s_foodImg, mx - fi->w / 2, y - fi->h / 2);
  }
  draw::show(s_foodImg, showFood);
}

void showSleepZ(bool active, uint32_t sinceStart) {
  if (active) {
    const SpeciesAnchors a = pet_view::anchors();   // beside the live head, clear of the sleep gear
    // The box spans the path (Z cell 16x22 at the largest size).
    const int bx = a.sleepX0 < a.sleepX1 ? a.sleepX0 : a.sleepX1;
    const int by = a.sleepY0 < a.sleepY1 ? a.sleepY0 : a.sleepY1;
    const int bw = (a.sleepX1 > a.sleepX0 ? a.sleepX1 - a.sleepX0 : a.sleepX0 - a.sleepX1) + 16;
    const int bh = (a.sleepY1 > a.sleepY0 ? a.sleepY1 - a.sleepY0 : a.sleepY0 - a.sleepY1) + 22;
    if (lv_obj_get_width(s_zBox) != bw || lv_obj_get_height(s_zBox) != bh) lv_obj_set_size(s_zBox, bw, bh);
    moveTo(s_zBox, bx, by);
    // The Z's step at 10 fps (~2 px a step): each step is a redraw of the box,
    // and they drift slowly anyway.
    const uint32_t t = sinceStart - sinceStart % SLEEP_STEP_MS;
    bool changed = false;
    for (int i = 0; i < SLEEP_ZS; i++) {
      const uint32_t ph = (t + (uint32_t)i * (SLEEP_CYCLE_MS / SLEEP_ZS)) % SLEEP_CYCLE_MS;
      const float p = (float)ph / SLEEP_CYCLE_MS;
      const int s = 1 + (int)(p * 2.0f);          // grows 1 -> 3 as it rises
      const int x = a.sleepX0 + (int)((a.sleepX1 - a.sleepX0) * p) - bx;
      const int y = a.sleepY0 + (int)((a.sleepY1 - a.sleepY0) * p) - by;
      if (x != s_zX[i] || y != s_zY[i] || s != s_zSize[i]) {
        s_zX[i] = x; s_zY[i] = y; s_zSize[i] = s;
        changed = true;
      }
    }
    if (changed) lv_obj_invalidate(s_zBox);
  }
  draw::show(s_zBox, active);
}

// The picture (a wish icon, the species' food or a daydream) draws straight from
// flash (a const image), so the bubble allocates and decodes nothing. It is centred
// on the cloud's middle from its own size: 40 px wishes and 64 px dreams alike.
bool showThought(bool show, const void* img) {
  if (!show || !img) {   // hidden, or no art -> no bubble
    draw::show(s_thought, false);
    return false;
  }
  if (img != s_thoughtSrc) {
    setSrc(s_thoughtImg, s_thoughtSrc, img);
    const lv_image_header_t& h = static_cast<const lv_image_dsc_t*>(img)->header;
    moveTo(s_thoughtImg, 56 - (int)h.w / 2, 35 - (int)h.h / 2);
  }
  const SpeciesAnchors a = pet_view::anchors();   // up-right of the live head
  moveTo(s_thought, a.dreamCx - 56, a.dreamCy - 35);
  pet_view::lookAt(a.dreamCx, a.dreamCy, pet_view::LOOK_DREAM);   // glance at the bubble
  draw::show(s_thought, true);
  return true;
}

const void* wishPicture(Wish w) {
  switch (w) {
    case Wish::Food:     { const FoodItem* f = activeSpecies().food; return f ? f->img : nullptr; }
    case Wish::Drink:    return &icon_wish_glass;
    case Wish::Play:     return &icon_wish_ball;
    case Wish::Clean:    return &icon_wish_soap;
    case Wish::Medicine: return &icon_wish_medicine;
    case Wish::None:     break;
  }
  return nullptr;
}

void showButterfly(bool active, uint32_t t, uint32_t period) {
  if (active) {
    const SpeciesAnchors a = pet_view::anchors();
    const float ph = (float)t / period * 6.2832f;                    // one loop
    const int x = a.mouthX + (int)(42.0f * sinf(ph));
    const int y = 80       + (int)(26.0f * sinf(ph * 2.0f));          // figure-8
    const bool flap = (t / 110) & 1;
    moveTo(s_fly, x - 15, y - 9);
    pet_view::lookAt(x, y, pet_view::LOOK_PROP);                      // eyes track the butterfly
    if (flap != s_flyFlap) { s_flyFlap = flap; lv_obj_invalidate(s_fly); }
  }
  draw::show(s_fly, active);
}

void showBubbles(bool active, uint32_t t) {
  const SpeciesAnchors a = pet_view::anchors();
  if (active) pet_view::mouthCue(pet_view::Mouth::Open);   // blowing bubbles
  int newest = -1, nx = 0, ny = 0;
  for (int i = 0; i < BUBBLES; i++) {
    bool on = false;
    if (active) {
      const int bt = (int)t - i * 480;                  // staggered spawn
      const float life = (float)bt / 1500.0f;
      if (bt >= 0 && life < 1.0f) {
        on = true;
        const int x = a.mouthX + (int)(9.0f * sinf(bt / 180.0f + i));
        const int y = a.mouthY - (int)(54.0f * life);
        const int kind = life > 0.82f ? -3 : 3 + (i & 1);
        moveTo(s_bub[i], x - 4, y - 4);
        if (i > newest) { newest = i; nx = x; ny = y; }
        if (kind != s_bubKind[i]) { s_bubKind[i] = kind; lv_obj_invalidate(s_bub[i]); }
      }
    }
    draw::show(s_bub[i], on);
  }
  if (newest >= 0) pet_view::lookAt(nx, ny, pet_view::LOOK_PROP);   // watch the newest bubble
}

void onSpeciesChanged() {
  showEat(false, 0, Consume::Food);
  showSleepZ(false, 0);
  showThought(false, nullptr);
  showButterfly(false, 0, 1);
  showBubbles(false, 0);
}

}  // namespace anim
