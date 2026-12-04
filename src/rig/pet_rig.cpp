#include "pet_rig.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// Not in LVGL 9.6's public headers (same declaration as src/render/sprite.h).
extern "C" void lv_image_cache_drop(const void* src);

// Rig log lines go to stdout (the serial console on the board, the terminal in the sim).
#define RIG_LOG(...) printf(__VA_ARGS__)

// ---- tuning (the spike's values; design D9/D10) ------------------------------
namespace {
const float BREATH_PX = 2.f;                 // head bob, grown-up px (whole-pixel steps)
const uint32_t BREATH_MS = 3400;
const float LOOK_PX = 3.f;                   // pupil travel, clamped to the measured range
const float HEAD_LEAN_X = 2.f;               // the face leans toward the finger
const float HEAD_LEAN_Y = 1.f;
const float LOOK_SMOOTH_MS = 90.f;
const uint32_t POINTER_HOLD_MS = 1500;       // eyes keep looking after the finger lifts
const float LOOK_SPAN_X = 70.f;              // px from the eyes for a full look
const float LOOK_SPAN_Y = 50.f;

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
}  // namespace

const RigProportions PetRig::GROWN_UP = {1.f, 1.f, 1.f};
const RigProportions PetRig::BABY = {0.45f, 0.62f, 1.15f};
bool PetRig::antialias = true;

// ---- object tree ---------------------------------------------------------------
void PetRig::create(lv_obj_t* parent) {
  // Transparent, full-parent, not clickable, never styled: no layer, children
  // use screen coordinates.
  root_ = lv_obj_create(parent);
  lv_obj_remove_style_all(root_);
  lv_obj_set_pos(root_, 0, 0);
  lv_obj_set_size(root_, LV_PCT(100), LV_PCT(100));
  lv_obj_set_clickable(root_, false);
  lv_obj_set_scrollable(root_, false);
  lv_obj_set_hidden(root_, true);
  for (int s = 0; s < S_COUNT; s++) {
    lv_obj_t* o = lv_image_create(root_);
    lv_image_set_pivot(o, 0, 0);      // scale from the top-left; place() centres it
    lv_image_set_antialias(o, antialias);
    lv_obj_set_clickable(o, false);
    lv_obj_set_hidden(o, true);
    slot_[s] = o;
    slot_role_[s] = -1;
  }
  resetCache();
}

void PetRig::resetCache() {
  for (int s = 0; s < S_COUNT; s++) last_[s] = {INT32_MIN, INT32_MIN, INT32_MIN, INT32_MIN, false};
}

// ---- part sets + the arena ---------------------------------------------------------
bool PetRig::attach(const PartSet* set, uint8_t* arena, size_t cap) {
  if (!set || !root_) return false;
  // Hide every slot first: the arena may be about to change under them.
  for (int s = 0; s < S_COUNT; s++) {
    lv_obj_set_hidden(slot_[s], true);
    slot_role_[s] = -1;
  }
  resetCache();
  set_ = set;
  arena_used_ = 0;

  // RAM tier, largest first (ties by role id), each copy 4-byte aligned.
  int order[R_COUNT];
  int n = 0;
  uint32_t need = 0;
  for (int r = 0; r < R_COUNT; r++) {
    dsc_[r] = set->parts[r].img ? *set->parts[r].img : lv_image_dsc_t{};
    if (set->parts[r].img && set->parts[r].ram) {
      order[n++] = r;
      need += PART_PADDED_BYTES(set->parts[r].img->data_size);
    }
  }
  uint8_t* base = arena;
  if (base) {
    const uintptr_t a = ((uintptr_t)base + (PART_ARENA_ALIGN - 1)) & ~(uintptr_t)(PART_ARENA_ALIGN - 1);
    const size_t skip = (size_t)(a - (uintptr_t)base);
    cap = cap > skip ? cap - skip : 0;
    base = (uint8_t*)a;
  }
  if (base && need <= cap) {
    for (int i = 0; i < n; i++)
      for (int j = i + 1; j < n; j++)
        if (set->parts[order[j]].img->data_size > set->parts[order[i]].img->data_size) {
          const int t = order[i]; order[i] = order[j]; order[j] = t;
        }
    uint32_t off = 0;
    for (int i = 0; i < n; i++) {
      const int r = order[i];
      const uint32_t sz = set->parts[r].img->data_size;
      memcpy(base + off, set->parts[r].img->data, sz);
      dsc_[r].data = base + off;
      off += PART_PADDED_BYTES(sz);
    }
    arena_used_ = off;
  } else if (base && n) {   // (no arena at all = drawing from flash on purpose)
    RIG_LOG("[rig] arena too small (%u > %u B): %s draws from flash\n", (unsigned)need,
            (unsigned)cap, set->species);
  }
  // The descriptors are the same objects as before a re-copy: drop any cache
  // entry so LVGL re-reads them (the cache is off today; this keeps it honest).
  for (int r = 0; r < R_COUNT; r++)
    if (set->parts[r].img) lv_image_cache_drop(&dsc_[r]);

  if (visible_) lv_obj_set_hidden(root_, false);
  return true;
}

void PetRig::detach() {
  if (!root_) return;
  lv_obj_set_hidden(root_, true);
  for (int s = 0; s < S_COUNT; s++) {
    lv_obj_set_hidden(slot_[s], true);
    lv_image_set_src(slot_[s], nullptr);   // never point into an arena someone else now owns
    slot_role_[s] = -1;
  }
  resetCache();
  set_ = nullptr;
  arena_used_ = 0;
}

void PetRig::setFeet(int32_t x, int32_t y) {
  feet_x_ = x;
  feet_y_ = y;
}

void PetRig::setVisible(bool visible) {
  visible_ = visible;
  if (!root_) return;
  if (visible && set_) lv_obj_set_hidden(root_, false);
  else lv_obj_set_hidden(root_, true);
}

void PetRig::setProportions(const RigProportions& p, uint32_t tween_ms, uint32_t now_ms) {
  from_ = cur_;
  to_ = p;
  tween_t0_ = now_ms;
  tween_ms_ = tween_ms;
  if (!tween_ms) cur_ = from_ = to_;
}

// ---- slots -------------------------------------------------------------------------
void PetRig::setSlotRole(Slot s, int role) {
  if (slot_role_[s] == role) return;
  lv_image_set_src(slot_[s], &dsc_[role]);
  slot_role_[s] = (int16_t)role;
}

void PetRig::hideSlot(Slot s) {
  if (last_[s].vis || last_[s].x == INT32_MIN) {
    lv_obj_set_hidden(slot_[s], true);
    last_[s].vis = false;
    last_[s].x = INT32_MIN + 1;   // "placed hidden" (not the never-placed marker)
  }
}

// Show `role` in slot `s`, centred where the part sits in rig space plus
// (ox, oy) grown-up px, scaled by `scale` (y additionally by `sy_mul`).
void PetRig::show(Slot s, int role, float ox, float oy, float scale, float sy_mul) {
  if (!has(role)) { hideSlot(s); return; }
  setSlotRole(s, role);
  const PartDef& d = set_->parts[role];
  float cx, cy;
  if (d.attach == PART_ATTACH_HEAD) {
    cx = head_x_ + (d.x + d.w * 0.5f - set_->neckX + ox) * sh_;
    cy = head_y_ + (d.y + d.h * 0.5f - set_->neckY + oy) * sh_;
  } else {
    cx = body_x_ + (d.x + d.w * 0.5f - set_->feetX + ox) * sb_;
    cy = body_y_ + (d.y + d.h * 0.5f - set_->feetY + oy) * sb_;
  }
  const float sx = scale, sy = scale * sy_mul;
  const int32_t zx = (int32_t)lroundf(sx * 256.f), zy = (int32_t)lroundf(sy * 256.f);
  const int32_t x = (int32_t)floorf(cx - d.w * sx * 0.5f + 0.5f);
  const int32_t y = (int32_t)floorf(cy - d.h * sy * 0.5f + 0.5f);
  lv_obj_t* o = slot_[s];
  Placed& l = last_[s];
  if (zx != l.sx) { lv_image_set_scale_x(o, (uint32_t)zx); l.sx = zx; }
  if (zy != l.sy) { lv_image_set_scale_y(o, (uint32_t)zy); l.sy = zy; }
  if (x != l.x || y != l.y) { lv_obj_set_pos(o, x, y); l.x = x; l.y = y; }
  if (!l.vis) { lv_obj_set_hidden(o, false); l.vis = true; }
}

bool PetRig::contains(int32_t x, int32_t y) const {
  if (!set_ || !visible_) return false;
  const Slot slots[2] = {S_BODY, S_HEAD};
  for (Slot s : slots) {
    const Placed& l = last_[s];
    if (!l.vis || slot_role_[s] < 0) continue;
    const PartDef& d = set_->parts[slot_role_[s]];
    const int32_t w = d.w * l.sx / 256, h = d.h * l.sy / 256;
    if (x >= l.x && x < l.x + w && y >= l.y && y < l.y + h) return true;
  }
  return false;
}

// ---- per-frame update ------------------------------------------------------------------
void PetRig::update(const RigInput& in) {
  if (!set_ || !visible_ || !root_) return;
  const PartSet& p = *set_;
  const uint32_t now = in.now_ms;
  const float dt = last_ms_ ? (float)(uint32_t)(now - last_ms_) : 33.f;
  last_ms_ = now;

  // Proportions tween (smoothstep). At exactly 1.0 every scale is 256: plain blits.
  if (tween_ms_) {
    float t = clampf((float)(uint32_t)(now - tween_t0_) / (float)tween_ms_, 0.f, 1.f);
    t = t * t * (3.f - 2.f * t);
    cur_ = {lerpf(from_.body, to_.body, t), lerpf(from_.head, to_.head, t),
            lerpf(from_.eye, to_.eye, t)};
    if (t >= 1.f) { cur_ = to_; tween_ms_ = 0; }
  }
  const float sb = cur_.body, sh = cur_.head, se = sh * cur_.eye;

  // Breathing: a whole-pixel head bob (no per-frame scaling on the grown-up).
  const float ph = (float)(now % BREATH_MS) / BREATH_MS;
  const float bob = roundf((1.f - cosf(ph * 6.2831853f)) * 0.5f * BREATH_PX);

  // Rig space = the grown-up canvas. Feet are pinned to the screen, the neck
  // rides on the (scaled) body, and the face hangs off the neck.
  const float neck_x = feet_x_ + (p.neckX - p.feetX) * sb;
  const float neck_y = feet_y_ + (p.neckY - p.feetY) * sb;

  // Gaze: finger (held POINTER_HOLD_MS after it lifts), else the animation
  // target, else centre.
  if (in.pointer) {
    ptr_seen_ = true;
    ptr_x_ = in.px;
    ptr_y_ = in.py;
    ptr_ms_ = now;
  }
  const bool finger = ptr_seen_ && (in.pointer || (uint32_t)(now - ptr_ms_) < POINTER_HOLD_MS);
  float tx = 0.f, ty = 0.f;
  if (finger || in.has_target) {
    const int32_t gx = finger ? ptr_x_ : in.tx, gy = finger ? ptr_y_ : in.ty;
    const PartDef& pl = p.parts[R_PUPIL_L];
    const PartDef& pr = p.parts[R_PUPIL_R];
    const float eye_mid_x = (pl.x + pl.w * 0.5f + pr.x + pr.w * 0.5f) * 0.5f;
    const float eye_mid_y = (pl.y + pl.h * 0.5f + pr.y + pr.h * 0.5f) * 0.5f;
    const float ex = neck_x + (eye_mid_x - p.neckX) * sh;
    const float ey = neck_y + (eye_mid_y - p.neckY) * sh;
    tx = clampf((gx - ex) / LOOK_SPAN_X, -1.f, 1.f);
    ty = clampf((gy - ey) / LOOK_SPAN_Y, -1.f, 1.f);
  }
  const float k = 1.f - expf(-dt / LOOK_SMOOTH_MS);
  look_x_ += (tx - look_x_) * k;
  look_y_ += (ty - look_y_) * k;

  // Placement context for show(): head leans toward the target + the bob.
  body_x_ = (float)feet_x_;
  body_y_ = (float)feet_y_;
  head_x_ = neck_x + roundf(look_x_ * HEAD_LEAN_X) * sh;
  head_y_ = neck_y + (roundf(look_y_ * HEAD_LEAN_Y) - bob) * sh;
  sb_ = sb;
  sh_ = sh;

  show(S_BODY, R_BODY, 0, 0, sb, 1.f);
  show(S_HEAD, R_HEAD, 0, 0, sh, 1.f);

  // Blink: open -> half (squashed pupils) -> closed arcs -> half -> open, ~0.2 s.
  int blink = 0;
  if (in.force_blink >= 0) {
    blink = in.force_blink;
  } else {
    if (!blinking_ && now >= next_blink_) { blinking_ = true; blink_t0_ = now; }
    if (blinking_) {
      const uint32_t e = now - blink_t0_;
      if (e < 50) blink = 1;
      else if (e < 150) blink = 2;
      else if (e < 200) blink = 1;
      else {
        blinking_ = false;
        rng_ = rng_ * 1103515245u + 12345u;
        const uint32_t r = (rng_ >> 16) % 100;
        next_blink_ = now + (r < 20 ? 250 : 2200 + r * 30);   // sometimes a double blink
      }
    }
  }

  // Pupils: whole-pixel travel, each eye clamped to its measured patch room.
  const float lx = roundf(look_x_ * LOOK_PX), ly = roundf(look_y_ * LOOK_PX);
  const float squash = blink == 1 ? 0.45f : 1.f;
  const struct { Slot slot; int pupil, closed; const int8_t* range; } eyes[2] = {
      {S_EYE_L, R_PUPIL_L, R_CLOSED_L, p.lookL}, {S_EYE_R, R_PUPIL_R, R_CLOSED_R, p.lookR}};
  for (const auto& e : eyes) {
    if (blink == 2 && has(e.closed)) {
      show(e.slot, e.closed, 0, 0, se, 1.f);
    } else {
      const float ox = clampf(lx, -(float)e.range[0], (float)e.range[1]);
      const float oy = clampf(ly, -(float)e.range[2], (float)e.range[3]);
      show(e.slot, e.pupil, ox, oy, se, squash);
    }
  }

  // Mouth: open while a finger is down on the pet itself.
  const bool open = in.force_mouth >= 0 ? in.force_mouth == 1
                                        : (in.pressed && contains(in.px, in.py));
  show(S_MOUTH, open && has(R_MOUTH_OPEN) ? R_MOUTH_OPEN : R_MOUTH_SMILE, 0, 0, sh, 1.f);

  // Extras arrive with expressions (pet-parts-rig group 4); keep them hidden.
  const Slot extras[] = {S_TAIL, S_DIRT_BODY, S_BOOK, S_EAR_L, S_EAR_R, S_SICK_FACE,
                         S_DIRT_FACE, S_SWEAT, S_SLEEP_GEAR, S_FLY};
  for (Slot s : extras) hideSlot(s);
}
