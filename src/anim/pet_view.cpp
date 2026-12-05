#include "pet_view.h"

#include <Arduino.h>
#include "../species/registry.h"   // activeSpecies()
#include "../species/species.h"
#include "../rig/pet_rig.h"
#include "../play/tricks.h"
#ifdef DEBUG_KEYS
#include <esp_heap_caps.h>
#endif

namespace {

PetRig     s_rig;
uint8_t*   s_arena   = nullptr;  // the parts arena (allocated first at boot, never freed)
size_t     s_arenaCap = 0;
bool       s_visible = true;
bool       s_rigOn   = false;    // a part set is attached (every species has one)
RigInput   s_lastIn;               // last frame's input (re-placing the parts after an attach)
// This frame's animation cues (lookAt / mouthCue), cleared after each tick.
uint8_t    s_lookPrio = 0;
int        s_lookX = 0, s_lookY = 0;
pet_view::Mouth s_mouth = pet_view::Mouth::Auto;
int        s_feetX = 0, s_feetY = 0;   // the resting feet placement (the hop offsets from it)
uint32_t   s_hopT0 = 0;                // millis() of the hop's start; 0 = none
bool       s_hopOn = false;
bool       s_feetOvOn = false;         // a game steers the feet (catch): overrides the rest placement
int        s_feetOvX = 0, s_feetOvY = 0;
bool       s_trickOn = false;          // a trick overlay is running (play-and-games 8)
play::Trick s_trick = play::Trick::Flip;
uint32_t   s_trickT0 = 0;
uint8_t    s_trickKey = 0xFF;          // the pose key last applied (a new key fires its cue)
bool       s_trickSpark = false;       // a spark cue waiting for takeTrickSpark()
constexpr uint32_t HOP_MS = 380;
constexpr int      HOP_PX = 14;
#ifdef DEBUG_KEYS
bool       s_baby = false;
uint32_t   s_trickFrames = 0;     // loops of the running trick / hop (8.1 spike: avg frame time)
uint32_t   s_mRenders = 0, s_mRenderUs = 0, s_mMaxUs = 0;   // refreshes that drew during it (onRefr)
uint8_t    s_mTrace[64], s_mTraceKey[64];                    // per-render ms + pose key of the running trick / hop (the [rig]   renders line)
const char* motionName() { return s_trickOn ? play::trickName(s_trick) : "hop"; }
void motionStart() { s_trickFrames = 0; s_mRenders = s_mRenderUs = s_mMaxUs = 0; }
void motionReport(uint32_t ms) {
  if (!s_trickFrames) return;
  Serial.printf("[rig] %s%s: %u frames, avg %.1f ms/frame; %u renders, render avg %.1f ms, max %.1f ms\n",
                s_trickOn ? "trick " : "", motionName(), (unsigned)s_trickFrames, (double)ms / s_trickFrames, (unsigned)s_mRenders,
                s_mRenders ? s_mRenderUs / 1000.0 / s_mRenders : 0.0, s_mMaxUs / 1000.0);
  Serial.print("[rig]   renders (key:ms):");
  for (uint32_t i = 0; i < s_mRenders && i < 64; i++) Serial.printf(" %u:%u", (unsigned)s_mTraceKey[i], (unsigned)s_mTrace[i]);
  Serial.println();
  s_trickFrames = 0;
}
uint32_t   s_sweepT0 = 0, s_sweepMs = 0;
uint32_t   s_anchorNext = 0;      // next [rig] head anchor line
#endif

const PartSet* activeParts() { return activeSpecies().parts; }

// The rig shows iff visible (its own container is shown only while attached).
void applyVisibility() { s_rig.setVisible(s_visible); }

void attachRig() {
  const uint32_t t0 = micros();
  s_rig.attach(activeParts(), s_arena, s_arenaCap);
  Serial.printf("[rig] %s attached: %u B of parts in the %u B arena (%u us)\n", activeSpecies().name,
                (unsigned)s_rig.arenaBytes(), (unsigned)s_arenaCap, (unsigned)(micros() - t0));
  // attach() hides every slot; place them again at once (a swap from the picker
  // runs inside lv_timer_handler(), which may render before the next tick()).
  s_lastIn.now_ms = millis();
  s_rig.update(s_lastIn);
}

}  // namespace

namespace pet_view {

void begin(lv_obj_t* parent, uint8_t* arena, size_t cap) {
  s_arena = arena;
  s_arenaCap = arena ? cap : 0;
  s_rig.create(parent);
}

void onSpeciesChanged() {
  const Species& sp = activeSpecies();
  s_rigOn = sp.parts != nullptr;
  if (s_rigOn) {
    // Feet where the species' art stands them (design D9; the part set
    // measures them inside the geom box, -1 = bottom-centre).
    const int fx = sp.parts->boxFeetX >= 0 ? sp.parts->boxFeetX : sp.geom.w / 2;
    const int fy = sp.parts->boxFeetY >= 0 ? sp.parts->boxFeetY : sp.geom.h;
    s_feetX = sp.geom.x + fx;
    s_feetY = sp.geom.y + fy;
    s_hopOn = false;
    s_trickOn = false;
    s_rig.clearMotion();
    s_feetOvOn = false;
    s_rig.setFeet(s_feetX, s_feetY);
    attachRig();
  } else {
    s_rig.detach();   // a species without parts (never shipped) draws nothing
  }
  s_rig.setBody(-1);   // a kick cut short by the swap leaves no kick body behind
  applyVisibility();
}

void showEmotion(Emotion e) {
  if (!s_rigOn) return;
  // The expression for `e` from the parts it has. It replaces whatever showed
  // before: the standing body (a kick cut short) and no idle overlay.
  s_rig.setBody(-1);
  s_rig.setExpression(expressionFor(e, s_rig.roles()));
}

void showIdleFrame(const char* pose) {
  if (!s_rigOn) return;   // idle looks + tics as motions of the parts (design D7)
#ifdef DEBUG_KEYS
  Serial.printf("[rig] idle %s\n", pose ? pose : "?");
#endif
  s_rig.playIdle(pose);
}

void showSpecial(Special s, Emotion e) {
  if (!s_rigOn) return;   // the kick bodies in the body slot; the head stays rig-driven
  if (s == Special::None) showEmotion(e);
  else s_rig.setBody(s == Special::Kick2 ? R_BODY_KICK2 : R_BODY_KICK1);
}

void setVisible(bool visible) {
  s_visible = visible;
  if (!visible && s_trickOn) { s_trickOn = false; s_rig.clearMotion(); }
  applyVisibility();
}

bool visible() { return s_visible; }

SpeciesAnchors anchors() {
  const Species& sp = activeSpecies();
  RigAnchors r;
  if (!s_rigOn || !s_rig.anchors(r)) return sp.anchors;
  // Derived from the live head (offsets match the old fixed layout: the food
  // drops from just below the head top, the Z's rise from beside the head and
  // clear of any sleep gear, the daydream bubble sits up-right of the head).
  SpeciesAnchors a;
  a.mouthX = r.mouthX;
  a.mouthY = r.mouthY;
  a.foodDropY = r.headY + 11;
  a.sleepX0 = r.headX + r.headHalfW + 12;
  a.sleepY0 = r.headY + 40;
  a.sleepX1 = a.sleepX0 + 14;
  a.sleepY1 = r.headY - 4 < 34 ? 34 : r.headY - 4;   // the Z's clear the 26 px top bar (candy-redesign 3.6)
  a.dreamCx = r.headX + r.headHalfW + 21;
  a.dreamCy = r.headY + 1 < 63 ? 63 : r.headY + 1;    // the cloud (35 px above its centre) clears the top bar
  return a;
}

void lookAt(int x, int y, uint8_t prio) {
  if (prio < s_lookPrio) return;
  s_lookPrio = prio;
  s_lookX = x;
  s_lookY = y;
}

bool tricking() { return s_trickOn; }

bool takeTrickSpark(int& x, int& y) {
  if (!s_trickSpark) return false;
  s_trickSpark = false;
  int hw = 0;
  return petHeadAnchor(x, y, hw);
}

bool trick(play::Trick t, uint32_t now) {
  if (!s_rigOn || !s_visible || s_feetOvOn || s_trickOn) return false;
  s_trickOn = true;
  s_trick = t;
  s_trickT0 = now ? now : 1;
  s_trickKey = 0xFF;
  s_trickSpark = false;
#ifdef DEBUG_KEYS
  motionStart();
#endif
  if (s_hopOn) {                   // a hop cut short: land on the rest placement (it may be mid-air)
    s_hopOn = false;
    s_rig.setFeet(s_feetX, s_feetY);
  }
  return true;
}

void hop(uint32_t now) {
  if (!s_rigOn || !s_visible || s_trickOn) return;
  s_hopOn = true;
  s_hopT0 = now;
#ifdef DEBUG_KEYS
  motionStart();
#endif
}

void setFeetOverride(bool on, int x, int y) {
  s_feetOvOn = on;
  s_feetOvX = x;
  s_feetOvY = y;
  if (s_rigOn && s_visible) s_rig.setFeet(on ? x : s_feetX, on ? y : s_feetY);   // off: back to the rest placement at once
}

void mouthCue(Mouth m) { s_mouth = m; }

void tick(uint32_t now, bool touchDown, int tx, int ty) {
  RigInput& in = s_lastIn;
  in.has_target = in.watch = s_lookPrio > 0;
  in.tx = s_lookX;
  in.ty = s_lookY;
  in.force_mouth = s_mouth == Mouth::Open ? 1 : s_mouth == Mouth::Closed ? 2 : -1;
  s_lookPrio = 0;
  s_mouth = Mouth::Auto;
  if (!s_rigOn || !s_visible) return;
  if (s_trickOn) {   // the overlay: a keyframe pose, cleared (identity) when the table ends
    play::TrickPose tp;
    if (s_feetOvOn || !play::trickPose(s_trick, now - s_trickT0, tp)) {
#ifdef DEBUG_KEYS
      motionReport(now - s_trickT0);
#endif
      s_trickOn = false;
      s_rig.clearMotion();
    } else {
#ifdef DEBUG_KEYS
      s_trickFrames++;
#endif
      PetRig::Motion m;
      m.dx = tp.dx; m.dy = tp.dy; m.headDx = tp.headDx; m.headDy = tp.headDy; m.look = tp.look;
      m.ears = tp.flags & play::POSE_EARS; m.tail = tp.flags & play::POSE_TAIL;
      m.grin = tp.flags & play::POSE_GRIN; m.shut = tp.flags & play::POSE_SHUT;
      m.wink = tp.flags & play::POSE_WINK; m.star = tp.flags & play::POSE_STAR;
      m.mouthO = tp.flags & play::POSE_O; m.tongue = tp.flags & play::POSE_TONGUE;
      m.upsideDown = tp.flags & play::POSE_UPSIDE;
      s_rig.setMotion(m);
      if (tp.key != s_trickKey) {   // a new pose: its one-shot cue
        s_trickKey = tp.key;
        if (tp.flags & play::POSE_SPARK) s_trickSpark = true;
      }
    }
  }
  if (s_feetOvOn) {
    s_hopOn = false;
    s_rig.setFeet(s_feetOvX, s_feetOvY);
  } else if (s_hopOn) {                       // feet follow a half sine; land exactly back on the rest placement
    const uint32_t t = now - s_hopT0;
#ifdef DEBUG_KEYS
    if (t >= HOP_MS) motionReport(t); else s_trickFrames++;
#endif
    if (t >= HOP_MS) { s_hopOn = false; s_rig.setFeet(s_feetX, s_feetY); }
    else s_rig.setFeet(s_feetX, s_feetY - (int)(HOP_PX * sinf(3.14159265f * (float)t / (float)HOP_MS)));
  }
#ifdef DEBUG_KEYS
  if (s_sweepMs && now - s_sweepT0 < s_sweepMs) {   // synthetic finger: an ellipse over the screen
    const float ph = (float)(now - s_sweepT0) / 2500.f * 6.2831853f;
    touchDown = true;
    tx = 160 + (int)(130.f * sinf(ph));
    ty = 120 + (int)(95.f * sinf(ph * 2.f + 0.7f));
  } else if (s_sweepMs) {
    s_sweepMs = 0;
    Serial.println("[rig] sweep done");
  }
#endif
  in.now_ms = now;
  in.pointer = touchDown;   // eyes follow a finger anywhere on the screen
  in.pressed = touchDown;   // the rig opens the mouth only if it is ON the pet
  in.px = tx;
  in.py = ty;
  s_rig.update(in);
}

bool onRig() { return s_rigOn; }

void setProportions(float body, float head, float eye, uint32_t tweenMs, uint32_t now) {
  RigProportions p;
  p.body = body; p.head = head; p.eye = eye;
  s_rig.setProportions(p, tweenMs, now);
}

#ifdef DEBUG_KEYS
void toggleBaby(uint32_t now) {
  s_baby = !s_baby;
  s_rig.setProportions(s_baby ? PetRig::BABY : PetRig::GROWN_UP, 600, now);
  Serial.printf("[rig] proportions -> %s\n", s_baby ? "baby" : "grown-up");
  s_anchorNext = now;   // log the head anchor through the whole tween
}

void sweep(uint32_t now, uint32_t ms) {
  s_sweepT0 = now;
  s_sweepMs = ms;
  Serial.printf("[rig] sweep %u ms (%s)\n", (unsigned)ms, s_baby ? "baby" : "grown-up");
}
#endif

#ifdef DEBUG_KEYS
// Render + flush time per refresh that actually drew something
// (LV_EVENT_REFR_START .. REFR_READY, counted only after RENDER_START), and the
// share of it spent drawing the rig's own parts (the container's
// DRAW_MAIN_BEGIN .. DRAW_POST_END, summed over the refresh's areas; without an
// OS LVGL's software renderer draws synchronously, so this is the blit cost).
namespace {
uint32_t s_t0 = 0, s_frames = 0, s_sumUs = 0, s_maxUs = 0, s_statT0 = 0;
uint32_t s_rigT0 = 0, s_rigFrameUs = 0, s_rigSumUs = 0, s_rigMaxUs = 0;
bool s_drew = false, s_hooked = false;
void onRefr(lv_event_t* e) {
  switch (lv_event_get_code(e)) {
    case LV_EVENT_REFR_START:  s_t0 = micros(); s_drew = false; s_rigFrameUs = 0; break;
    case LV_EVENT_RENDER_START: s_drew = true; break;
    case LV_EVENT_REFR_READY:
      if (s_drew) {
        const uint32_t us = micros() - s_t0;
        s_frames++; s_sumUs += us;
        if (us > s_maxUs) s_maxUs = us;
        s_rigSumUs += s_rigFrameUs;
        if (s_rigFrameUs > s_rigMaxUs) s_rigMaxUs = s_rigFrameUs;
        if (s_trickOn || s_hopOn) {
          if (s_mRenders < 64) { s_mTrace[s_mRenders] = (uint8_t)(us / 1000 > 255 ? 255 : us / 1000); s_mTraceKey[s_mRenders] = s_trickKey; }
          s_mRenders++; s_mRenderUs += us; if (us > s_mMaxUs) s_mMaxUs = us;
        }
      }
      break;
    default: break;
  }
}
void onRigDraw(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_DRAW_MAIN_BEGIN) s_rigT0 = micros();
  else s_rigFrameUs += micros() - s_rigT0;
}
}  // namespace

void debugStats(uint32_t now) {
  if (!s_hooked) {
    lv_display_t* d = lv_display_get_default();
    if (!d) return;
    lv_display_add_event_cb(d, onRefr, LV_EVENT_REFR_START, nullptr);
    lv_display_add_event_cb(d, onRefr, LV_EVENT_RENDER_START, nullptr);
    lv_display_add_event_cb(d, onRefr, LV_EVENT_REFR_READY, nullptr);
    if (lv_obj_t* r = s_rig.root()) {
      lv_obj_add_event_cb(r, onRigDraw, LV_EVENT_DRAW_MAIN_BEGIN, nullptr);
      lv_obj_add_event_cb(r, onRigDraw, LV_EVENT_DRAW_POST_END, nullptr);
    }
    s_hooked = true;
    s_statT0 = now;
    return;
  }
  // petHeadAnchor once a second (every 100 ms while the proportions tween).
  if ((int32_t)(now - s_anchorNext) >= 0) {
    int x = 0, y = 0, hw = 0;
    const bool ok = petHeadAnchor(x, y, hw);
    if (ok) Serial.printf("[rig] head anchor: 1 x=%d y=%d halfW=%d\n", x, y, hw);
    else    Serial.printf("[rig] head anchor: 0 (%s)\n", !s_rigOn ? "no parts" : "hidden");
    s_anchorNext = now + (s_rigOn && s_rig.tweening() ? 100 : 1000);
  }
  if (now - s_statT0 < 3000) return;
  Serial.printf("[rig] %s %s: %u frames, %.1f ms avg, %.1f ms max (pet parts %.1f avg, %.1f max), "
                "free=%u largest8bit=%u\n",
                activeSpecies().name, s_rigOn ? "rig" : "none", (unsigned)s_frames,
                s_frames ? s_sumUs / 1000.f / s_frames : 0.f, s_maxUs / 1000.f,
                s_frames ? s_rigSumUs / 1000.f / s_frames : 0.f, s_rigMaxUs / 1000.f,
                (unsigned)ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  s_frames = s_sumUs = s_maxUs = s_rigSumUs = s_rigMaxUs = 0;
  s_statT0 = now;
}
#endif

}  // namespace pet_view

bool petHeadAnchor(int& x, int& y, int& halfW) {
  RigAnchors r;
  if (!s_rigOn || !s_visible || !s_rig.anchors(r)) return false;
  x = r.headX;
  y = r.headY;
  halfW = r.headHalfW;
  return true;
}
