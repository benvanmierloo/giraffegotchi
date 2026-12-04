#include "engine.h"
#include "pet_view.h"          // the one pose-write seam (sprite decode or the rig)
#include "../ui.h"                 // art primitives + geometry accessors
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
  pet_view::showEmotion(e);                     // sprite: emotion -> pose -> descriptor folder; rig: expression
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
    if (now >= ticStepNext_) {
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
  } else if (set->ticN && now >= ticNext_) {          // start the next tic (cycles kinds)
    ticKind_   = (ticKind_ + 1) % set->ticN;
    ticActive_ = true; ticIdx_ = 0;
    pet_view::showIdleFrame(set->tics[ticKind_].frames[0]);
    ticStepNext_ = now + set->tics[ticKind_].cadenceMs;
  } else if (set->idle.n && now >= rotNext_) {        // idle face rotation
    rotIdx_ = (rotIdx_ + 1) % set->idle.n;
    pet_view::showIdleFrame(set->idle.frames[rotIdx_]);
    rotNext_ = now + set->idle.cadenceMs;
  }
}

}  // namespace anim

// ---------------------------------------------------------------- foreground pool
namespace {

const int      FOOD_R = 13;
const uint32_t SLEEP_CYCLE_MS = 2400;
const uint32_t SLEEP_STEP_MS = 100;
const int      SLEEP_ZS = 3;
const int      DREAM_OBJ = 64;     // dream-object size (px) == prep_sprite DREAM_PX
const int      BUBBLES = 4;

// Food: the active species' sprite, decoded once per FoodItem*. Keyed on the
// POINTER, not the sprite name: two species can both name it "food" (identical
// literals pool to one pointer), so keying on the name showed the previous
// species' food after a swap.
SpriteBuf       s_food;
const FoodItem* s_foodItem = nullptr;
bool            s_foodOk   = false;

lv_obj_t* s_foodImg;
lv_obj_t* s_apple;     int s_appleR = 0;          // drawn apple (species with no food sprite)
lv_obj_t* s_glass;     int s_glassFill = -1;
// The sleep Z's share ONE object spanning their path: a frame where any Z moved
// invalidates one small area instead of up to six (old + new per Z). Measured on
// the board: the per-area redraw overhead of six areas cost ~20 ms a frame.
lv_obj_t* s_zBox; int s_zX[SLEEP_ZS], s_zY[SLEEP_ZS], s_zSize[SLEEP_ZS] = {0};
lv_obj_t* s_dream;     lv_obj_t* s_dreamImg;
lv_obj_t* s_fly;       bool s_flyFlap = false;
lv_obj_t* s_bub[BUBBLES]; int s_bubKind[BUBBLES] = {0};   // r (3/4) or -3 (pop sparkle)

SpriteBuf      s_dreamBuf;                        // borrows the scratch buffer (setDreamScratch); never owns
const Species* s_dreamSp   = nullptr;
int            s_dreamIcon = -1;

lv_area_t coords(lv_event_t* e) {
  lv_area_t a;
  lv_obj_get_coords(static_cast<lv_obj_t*>(lv_event_get_target(e)), &a);
  return a;
}

// Object boxes: apple 32x36 anchored (+16,+20); glass 18x24 centred; Z 16x22
// top-left; dream cloud 110x92 anchored (+56,+35); butterfly 31x20 (+15,+9);
// bubble 9x9 centred.
void appleDraw(lv_event_t* e) { DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e); drawApple(dc, a.x1 + 16, a.y1 + 20, s_appleR); }
void glassDraw(lv_event_t* e) { DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e); drawDrink(dc, a.x1 + 9, a.y1 + 12, s_glassFill); }
void zDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e);
  for (int i = 0; i < SLEEP_ZS; i++) drawZ(dc, a.x1 + s_zX[i], a.y1 + s_zY[i], s_zSize[i], 0x000F);
}
void dreamDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e);
  const int x = a.x1 + 56, y = a.y1 + 35;
  draw::fillCircle(dc, x,      y,      34, 0xFFFF);   // thought cloud (holds a 64px object)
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

void ensureFood() {
  const FoodItem* food = activeSpecies().food;
  if (food == s_foodItem) return;
  s_foodItem = food;
  s_foodOk = false;
  sprite::release(s_food);
  if (!food) return;
  // A missing food sprite safely no-ops: decode fails -> buffer freed -> nothing shown.
  if (sprite::alloc(s_food, food->w, food->h) && sprite::decodePose(s_food, food->sprite)) s_foodOk = true;
  else sprite::release(s_food);
}

void releaseDream() {   // the buffer is borrowed: unbind + forget, never free
  if (s_dreamImg) lv_image_set_src(s_dreamImg, nullptr);
  s_dreamBuf.path[0] = 0;
  s_dreamSp = nullptr; s_dreamIcon = -1;
}

}  // namespace

namespace anim {

void buildForeground(lv_obj_t* parent) {
  s_foodImg = lv_image_create(parent);
  s_food.img = s_foodImg;
  draw::show(s_foodImg, false);
  s_apple = draw::obj(parent, 0, 0, 32, 36, appleDraw);  draw::show(s_apple, false);
  s_glass = draw::obj(parent, 0, 0, 18, 24, glassDraw);  draw::show(s_glass, false);
  s_zBox = draw::obj(parent, 0, 0, 16, 22, zDraw);
  draw::show(s_zBox, false);
  s_dream = draw::obj(parent, 0, 0, 110, 92, dreamDraw);
  s_dreamImg = lv_image_create(s_dream);
  lv_obj_set_pos(s_dreamImg, 56 - DREAM_OBJ / 2, 35 - DREAM_OBJ / 2);
  s_dreamBuf.img = s_dreamImg;
  draw::show(s_dream, false);
  s_fly = draw::obj(parent, 0, 0, 31, 20, flyDraw);  draw::show(s_fly, false);
  for (int i = 0; i < BUBBLES; i++) {
    s_bub[i] = draw::obj(parent, 0, 0, 9, 9);
    lv_obj_add_event_cb(s_bub[i], bubDraw, LV_EVENT_DRAW_MAIN, (void*)(intptr_t)i);
    draw::show(s_bub[i], false);
  }
}

void showEat(bool active, uint32_t t, Consume kind) {
  const bool water = active && kind == Consume::Water;
  const bool food  = active && kind == Consume::Apple;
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
    moveTo(s_glass, mx - 9, y - 12);
    if (fill != s_glassFill) { s_glassFill = fill; lv_obj_invalidate(s_glass); }
  }
  draw::show(s_glass, water);

  // Food: the species' own sprite; the drawn apple only for a species with no FoodItem.
  bool showSprite = false, showApple = false;
  if (food) {
    ensureFood();
    if (activeSpecies().food) {
      if (s_foodOk) {
        moveTo(s_foodImg, mx - s_food.dsc.header.w / 2, y - s_food.dsc.header.h / 2);
        showSprite = true;
      }
    } else {
      int r = step < 0 ? FOOD_R : FOOD_R - step * (FOOD_R / EAT_BITES + 1);
      if (r < 2) r = 2;
      moveTo(s_apple, mx - 16, y - 20);
      if (r != s_appleR) { s_appleR = r; lv_obj_invalidate(s_apple); }
      showApple = true;
    }
  }
  draw::show(s_foodImg, showSprite);
  draw::show(s_apple, showApple);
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

void setDreamScratch(uint8_t* data, size_t cap) {
  s_dreamBuf.data = data;
  s_dreamBuf.cap  = data ? cap : 0;
}

// The wish object is decoded into a BORROWED scratch buffer (the kick ball's —
// a daydream never overlaps a kick), so a daydream allocates nothing: a 12 KB
// malloc per bubble fragmented the heap until LVGL's draw-time mallocs failed.
bool showDaydream(bool show, int icon) {
  const Species& sp = activeSpecies();
  if (!show || sp.dreamN == 0) {
    draw::show(s_dream, false);
    if (s_dreamIcon >= 0 || s_dreamSp) releaseDream();
    return false;
  }
  if (s_dreamSp != &sp || s_dreamIcon != icon) {   // (re)decode on a new (species, icon)
    releaseDream();
    s_dreamSp = &sp; s_dreamIcon = icon;
    char pose[24];
    snprintf(pose, sizeof(pose), "dream%d", icon + 1);   // prep flattens objects/ -> <folder>/dreamN.png
    s_dreamBuf.img = nullptr;                      // decode, then bind (the image may show another dsc)
    if (s_dreamBuf.data && sprite::decodePose(s_dreamBuf, pose)) sprite::bind(s_dreamBuf, s_dreamImg);
    else s_dreamBuf.path[0] = 0;                   // no art -> no bubble (and don't retry every frame)
  }
  const bool ok = s_dreamBuf.path[0] != 0;
  if (ok) {
    const SpeciesAnchors a = pet_view::anchors();   // up-right of the live head
    moveTo(s_dream, a.dreamCx - 56, a.dreamCy - 35);
    pet_view::lookAt(a.dreamCx, a.dreamCy, pet_view::LOOK_DREAM);   // glance at the bubble
  }
  draw::show(s_dream, ok);
  return ok;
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
  showEat(false, 0, Consume::Apple);
  showSleepZ(false, 0);
  showDaydream(false, 0);
  showButterfly(false, 0, 1);
  showBubbles(false, 0);
  // The food cache is keyed on the FoodItem*; it re-decodes on the next FEED.
}

}  // namespace anim
