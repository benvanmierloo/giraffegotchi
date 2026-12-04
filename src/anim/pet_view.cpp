#include "pet_view.h"

#include <Arduino.h>
#include "../species/registry.h"   // activeSpecies()
#include "../species/species.h"
#include "../rig/pet_rig.h"
#ifdef DEBUG_KEYS
#include <esp_heap_caps.h>
#endif

namespace {

PetRig     s_rig;
SpriteBuf* s_pose    = nullptr;
lv_obj_t*  s_petImg  = nullptr;
bool       s_visible = true;
bool       s_rigOn   = false;    // the active species is drawn by the rig
RigInput   s_lastIn;               // last frame's input (re-placing the parts after an attach)

const PartSet* activeParts() { return activeSpecies().parts; }

// One rule for what shows: the sprite image iff visible && !rig; the rig iff
// visible && rig (the rig's own container is shown only while attached).
void applyVisibility() {
  if (s_petImg) lv_obj_set_hidden(s_petImg, !(s_visible && !s_rigOn));
  s_rig.setVisible(s_visible);
}

void attachRig() {
  const uint32_t t0 = micros();
  s_rig.attach(activeParts(), s_pose ? s_pose->data : nullptr, s_pose ? s_pose->cap : 0);
  Serial.printf("[rig] %s attached: %u B of parts in the %u B arena (%u us)\n", activeSpecies().name,
                (unsigned)s_rig.arenaBytes(), (unsigned)(s_pose ? s_pose->cap : 0),
                (unsigned)(micros() - t0));
  // attach() hides every slot; place them again at once. closePicker() runs
  // from inside lv_timer_handler(), which may render before the next tick().
  s_lastIn.now_ms = millis();
  s_rig.update(s_lastIn);
}

}  // namespace

namespace pet_view {

void begin(lv_obj_t* parent, SpriteBuf* pose, lv_obj_t* petImg) {
  s_pose = pose;
  s_petImg = petImg;
  s_rig.create(parent);
}

void onSpeciesChanged() {
  const Species& sp = activeSpecies();
  if (s_petImg) lv_obj_set_pos(s_petImg, sp.geom.x, sp.geom.y);
  s_rigOn = sp.parts != nullptr;
  if (s_rigOn) {
    // Feet where the whole-pose sprite's feet stood (design D9; the part set
    // measures them inside the geom box, -1 = bottom-centre).
    const int fx = sp.parts->boxFeetX >= 0 ? sp.parts->boxFeetX : sp.geom.w / 2;
    const int fy = sp.parts->boxFeetY >= 0 ? sp.parts->boxFeetY : sp.geom.h;
    s_rig.setFeet(sp.geom.x + fx, sp.geom.y + fy);
    attachRig();
  } else {
    s_rig.detach();   // before any decode: the slots must stop pointing into the arena
  }
  applyVisibility();
}

void showEmotion(Emotion e) {
  if (s_rigOn) {   // the expression for `e` from the parts it has; never a decode
    s_rig.setExpression(expressionFor(e, s_rig.roles()));
    return;
  }
  if (s_pose) sprite::decodeEmotion(*s_pose, e);
}

void showIdleFrame(const char* pose) {
  if (s_rigOn) return;   // pet-parts-rig group 5: rig.playIdle(pose)
  if (s_pose) sprite::decodePose(*s_pose, pose);
}

void showSpecial(Special s, Emotion e) {
  if (s_rigOn) return;   // pet-parts-rig group 5: the kick bodies in the body slot
  if (!s_pose) return;
  if (s == Special::Kick2)      sprite::decodePose(*s_pose, "kick2");   // a failed decode logs [png]
  else if (s == Special::Kick1) sprite::decodePose(*s_pose, "kick1");
  else                          sprite::decodeEmotion(*s_pose, e);
}

void restoreAfterArena() {
  if (s_rigOn) attachRig();             // re-copy the RAM-tier parts
  else if (s_pose) sprite::reload(*s_pose);
}

void setVisible(bool visible) {
  s_visible = visible;
  applyVisibility();
}

bool visible() { return s_visible; }

void tick(uint32_t now, bool touchDown, int tx, int ty) {
  if (!s_rigOn || !s_visible) return;
  RigInput& in = s_lastIn;
  in.now_ms = now;
  in.pointer = touchDown;   // eyes follow a finger anywhere on the screen
  in.pressed = touchDown;   // the rig opens the mouth only if it is ON the pet
  in.px = tx;
  in.py = ty;
  s_rig.update(in);
}

bool onRig() { return s_rigOn; }

#ifdef DEBUG_KEYS
// Render + flush time per refresh that actually drew something
// (LV_EVENT_REFR_START .. REFR_READY, counted only after RENDER_START).
namespace {
uint32_t s_t0 = 0, s_frames = 0, s_sumUs = 0, s_maxUs = 0, s_statT0 = 0;
bool s_drew = false, s_hooked = false;
void onRefr(lv_event_t* e) {
  switch (lv_event_get_code(e)) {
    case LV_EVENT_REFR_START:  s_t0 = micros(); s_drew = false; break;
    case LV_EVENT_RENDER_START: s_drew = true; break;
    case LV_EVENT_REFR_READY:
      if (s_drew) {
        const uint32_t us = micros() - s_t0;
        s_frames++; s_sumUs += us;
        if (us > s_maxUs) s_maxUs = us;
      }
      break;
    default: break;
  }
}
}  // namespace

void debugStats(uint32_t now) {
  if (!s_hooked) {
    lv_display_t* d = lv_display_get_default();
    if (!d) return;
    lv_display_add_event_cb(d, onRefr, LV_EVENT_REFR_START, nullptr);
    lv_display_add_event_cb(d, onRefr, LV_EVENT_RENDER_START, nullptr);
    lv_display_add_event_cb(d, onRefr, LV_EVENT_REFR_READY, nullptr);
    s_hooked = true;
    s_statT0 = now;
    return;
  }
  if (now - s_statT0 < 3000) return;
  Serial.printf("[rig] %s %s: %u frames, %.1f ms avg, %.1f ms max, free=%u largest8bit=%u\n",
                activeSpecies().name, s_rigOn ? "rig" : "sprite", (unsigned)s_frames,
                s_frames ? s_sumUs / 1000.f / s_frames : 0.f, s_maxUs / 1000.f,
                (unsigned)ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  s_frames = s_sumUs = s_maxUs = 0;
  s_statT0 = now;
}
#endif

}  // namespace pet_view
