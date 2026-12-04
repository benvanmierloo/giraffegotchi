#include "catchgame.h"
#include "fx.h"
#include "gameshell.h"
#include "icons.h"
#include "../core/play.h"
#include "../play/tuning.h"
#include <stdio.h>

namespace catch_game {
namespace {

using namespace play_tune;

constexpr int SCR_W = 320, SCR_H = 240;
constexpr int FEET_Y = SCR_H - 4;       // the pet stands on the bottom edge (no button bar in a game)
constexpr int STAR_W = 12, STAR_SCALE = 512;   // icon_p_star drawn at 2x: 24 px

struct Item {
  lv_obj_t* img = nullptr;
  bool      live = false, star = false;
  int16_t   x = 0;                      // centre x
  int16_t   speed = 0;                  // px/s
  uint32_t  t0 = 0;                     // spawn time
  int16_t   lastY = -9999;
};

Item      s_item[CATCH_POOL];
bool      s_built = false, s_on = false;
PetHooks  s_hooks = {nullptr, nullptr, nullptr};
const lv_image_dsc_t* s_food = nullptr;
int       s_foodW = 0, s_foodH = 0, s_scale = 256;
uint32_t  s_t0 = 0, s_last = 0, s_nextSpawn = 0, s_mouthUntil = 0, s_rng = 1;
int       s_count = 0, s_hudCount = -1, s_hudSecs = -1;
int       s_feetX = 160;
bool      s_haveTarget = false;

uint32_t rnd() { s_rng = s_rng * 1664525u + 1013904223u; return s_rng >> 8; }

int itemW(const Item& it) { return it.star ? STAR_W * STAR_SCALE / 256 : s_foodW; }
int itemH(const Item& it) { return it.star ? STAR_W * STAR_SCALE / 256 : s_foodH; }

void setHud(int secs) {
  if (s_count == s_hudCount && secs == s_hudSecs) return;
  s_hudCount = s_count;
  s_hudSecs = secs;
  char b[24];
  snprintf(b, sizeof(b), "%d   %ds", s_count, secs);
  gameshell::setTitle(b);
}

void spawn(uint32_t now) {
  for (int i = 0; i < CATCH_POOL; i++) {
    Item& it = s_item[i];
    if (it.live) continue;
    it.live = true;
    it.star = !s_food || rnd() % CATCH_STAR_ODDS == 0;     // no food art: every item is a star
    it.x = (int16_t)(CATCH_X_MIN + rnd() % (CATCH_X_MAX - CATCH_X_MIN + 1));
    it.speed = (int16_t)play::catchFallSpeed(rnd());
    it.t0 = now;
    it.lastY = -9999;
    if (it.star) {
      lv_image_set_src(it.img, &icon_p_star);
      lv_image_set_scale(it.img, STAR_SCALE);
    } else {
      lv_image_set_src(it.img, s_food);
      lv_image_set_scale(it.img, 256);
    }
    lv_obj_add_flag(it.img, LV_OBJ_FLAG_HIDDEN);           // shown by the first placement in tick()
    return;
  }   // five falling: the pool skips rather than queues
}

void hideAll() {
  for (int i = 0; i < CATCH_POOL; i++) {
    s_item[i].live = false;
    if (s_item[i].img) lv_obj_add_flag(s_item[i].img, LV_OBJ_FLAG_HIDDEN);
  }
}

}  // namespace

void build(lv_obj_t* screen) {
  if (s_built) return;
  s_built = true;
  for (int i = 0; i < CATCH_POOL; i++) {
    lv_obj_t* o = lv_image_create(screen);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_image_set_src(o, &icon_p_star);
    lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    s_item[i].img = o;
  }
}

void start(uint32_t now, const PetHooks& hooks, const lv_image_dsc_t* food, int foodW, int foodH,
           int scaleQ8, uint32_t seed) {
  s_hooks = hooks;
  s_food = food;
  s_foodW = foodW; s_foodH = foodH;
  s_scale = scaleQ8 > 0 ? scaleQ8 : 256;
  s_rng = seed ? seed : 1;
  s_t0 = s_last = now;
  s_nextSpawn = now + 400;
  s_mouthUntil = 0;
  s_count = 0;
  s_hudCount = s_hudSecs = -1;
  s_feetX = SCR_W / 2;
  s_haveTarget = false;
  s_on = true;
  hideAll();
  setHud((int)(CATCH_ROUND_MS / 1000));
  if (s_hooks.setFeet) s_hooks.setFeet(true, s_feetX, FEET_Y);
}

bool tick(uint32_t now, bool touchDown, int tx, int ty) {
  (void)ty;
  if (!s_on) return false;
  if ((int32_t)(now - s_t0) < 0) now = s_t0;   // the caller's frame clock can lag the start by a few ms (debug-key start)
  const uint32_t dt = now - s_last;
  s_last = now;
  const uint32_t el = now - s_t0;

  // The pet follows the finger's x (it stays where it is when the finger lifts).
  int mx = SCR_W / 2, my = 140, hw = 40;
  const bool haveMouth = s_hooks.mouth && s_hooks.mouth(mx, my, hw);
  if (touchDown) { s_haveTarget = true; s_feetX = play::steerStep(s_feetX, tx, dt, CATCH_STEER_PXS); }
  const int half = hw + 6;
  if (s_feetX < half) s_feetX = half;
  if (s_feetX > SCR_W - half) s_feetX = SCR_W - half;
  if (s_hooks.setFeet) s_hooks.setFeet(true, s_feetX, FEET_Y);
  if (s_hooks.mouthOpen && (int32_t)(s_mouthUntil - now) > 0) s_hooks.mouthOpen();

  if (el < CATCH_ROUND_MS && (int32_t)(now - s_nextSpawn) >= 0) {
    spawn(now);
    s_nextSpawn = now + play::catchSpawnDelay(rnd());
  }

  for (int i = 0; i < CATCH_POOL; i++) {
    Item& it = s_item[i];
    if (!it.live) continue;
    const int w = itemW(it), h = itemH(it);
    const int cy = -h / 2 + (int)((uint32_t)it.speed * (now - it.t0) / 1000);   // centre y, from the spawn time (dt-independent)
    if (haveMouth && play::catchHit(it.x - mx, cy - my, s_scale)) {
      s_count += play::catchScore(it.star);
      fx::burst(it.star ? fx::Particle::Star : fx::Particle::Spark, it.x, cy, 2, 10);
      s_mouthUntil = now + CATCH_MOUTH_MS;
      it.live = false;
      lv_obj_add_flag(it.img, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    if (cy - h / 2 > SCR_H) { it.live = false; lv_obj_add_flag(it.img, LV_OBJ_FLAG_HIDDEN); continue; }   // reached the ground: gone, no penalty
    if (cy != it.lastY) {
      it.lastY = (int16_t)cy;
      // the 12 px star is scaled 2x around its centre, so its box origin is the centre minus 6
      const int ox = it.star ? STAR_W / 2 : w / 2, oy = it.star ? STAR_W / 2 : h / 2;
      lv_obj_set_pos(it.img, it.x - ox, cy - oy);
      lv_obj_remove_flag(it.img, LV_OBJ_FLAG_HIDDEN);
    }
  }
  const uint32_t left = el >= CATCH_ROUND_MS ? 0 : CATCH_ROUND_MS - el;
  setHud((int)((left + 999) / 1000));
  return el >= CATCH_ROUND_MS;
}

void stop() {
  if (!s_on) return;
  s_on = false;
  hideAll();
  if (s_hooks.setFeet) s_hooks.setFeet(false, 0, 0);
  gameshell::setTitle(nullptr);
}

int count() { return s_count; }
int secondsLeft(uint32_t now) { const uint32_t el = now - s_t0; return el >= CATCH_ROUND_MS ? 0 : (int)((CATCH_ROUND_MS - el + 999) / 1000); }

}  // namespace catch_game
