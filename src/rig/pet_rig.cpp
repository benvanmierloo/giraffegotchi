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
const float HEAD_LEAN_X = 2.f;               // the face leans toward the finger (PartSet.leanPx overrides)
const float EAR_TIC_PX = 2.f;                // ear / crest lift when the set measured no tic offset
const float TAIL_TIC_PX = 2.f;               // resting-tail flick when the set measured no tic offset
const float HEAD_LEAN_Y = 1.f;
const float LOOK_SMOOTH_MS = 90.f;
const uint32_t POINTER_HOLD_MS = 1500;       // eyes keep looking after the finger lifts
const float LOOK_SPAN_X = 70.f;              // px from the eyes for a full look
const float LOOK_SPAN_Y = 50.f;
const float SLOW_LOOK_MUL = 4.f;             // sick: the gaze drifts 4x slower
const uint32_t HOP_MS = 320;                 // excited: a quick hop on entry
const float HOP_PX = 3.f;
const float FLY_PX_X = 3.f, FLY_PX_Y = 2.f;  // dirty: the fly buzzes around its spot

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
  for (int r = 0; r < R_COUNT; r++) ram_of_[r] = -1;
  resetCache();
}

void PetRig::resetCache() {
  for (int s = 0; s < S_COUNT; s++) {
    last_[s] = {INT32_MIN, INT32_MIN, INT32_MIN, INT32_MIN, false, false, 0, 0, 0};
    if (slot_[s]) {
      lv_image_set_pivot(slot_[s], 0, 0);
      lv_image_set_rotation(slot_[s], 0);
      lv_image_set_antialias(slot_[s], antialias);
    }
  }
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
  setTint(false);   // a tint belongs to the set (and expression) it was shown with
  set_ = set;
  arena_used_ = 0;

  // RAM tier, largest first (ties by role id), each copy 4-byte aligned.
  int order[R_COUNT];
  int n = 0;
  uint32_t need = 0;
  for (int r = 0; r < R_COUNT; r++) {
    ram_of_[r] = -1;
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
  if (base && need <= cap && n <= MAX_RAM_PARTS) {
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
      ram_dsc_[i] = *set->parts[r].img;
      ram_dsc_[i].data = base + off;
      ram_of_[r] = (int8_t)i;
      off += PART_PADDED_BYTES(sz);
      // The descriptor is the same object as before a re-copy: drop any cache
      // entry so LVGL re-reads it (the cache is off today; this keeps it honest).
      lv_image_cache_drop(&ram_dsc_[i]);
    }
    arena_used_ = off;
  } else if (base && n) {   // (no arena at all = drawing from flash on purpose)
    RIG_LOG("[rig] arena too small (%u B > %u B, %d parts, max %d): %s draws from flash\n",
            (unsigned)need, (unsigned)cap, n, MAX_RAM_PARTS, set->species);
  }

  if (visible_) lv_obj_set_hidden(root_, false);
  return true;
}

void PetRig::detach() {
  if (!root_) return;
  setTint(false);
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

// ---- expressions -------------------------------------------------------------------
void PetRig::setExpression(const Expression& x) {
  const bool hop = x.hop && !expr_.hop;   // hop only when an excited look starts
  expr_ = x;
  if (hop) hop_pending_ = true;
  clearIdle();   // an idle look / tic belongs to the face it was played on
}

void PetRig::clearIdle() {
  idle_grin_ = idle_tail_ = false;
  idle_look_ = idle_head_dy_ = 0;
  idle_ear_ = false;
}

void PetRig::playIdle(const char* name) {
  if (!name) return;
  const bool ears = has(R_EAR_L) || has(R_EAR_R) || has(R_CREST);
  if (!strcmp(name, "happy")) {              // the neutral face
    clearIdle();
  } else if (!strcmp(name, "happy2")) {      // a little lean + glance, alternating sides
    clearIdle();
    glance_side_ = (int8_t)-glance_side_;
    idle_look_ = glance_side_;
  } else if (!strcmp(name, "happy3")) {      // the grin
    clearIdle();
    idle_grin_ = true;
  } else if (!strcmp(name, "blink")) {
    blinkNow();
  } else if (!strcmp(name, "ears_up")) {     // ears / crest to their tic offset, or (none) a hop up
    if (ears) idle_ear_ = true; else idle_head_dy_ = -2;
  } else if (!strcmp(name, "ears_down")) {   // ears settle back, or back down from the hop
    if (ears) idle_ear_ = false; else idle_head_dy_ = 0;
  } else if (!strcmp(name, "tail_left")) {   // tail flick (only if the set has a tail)
    idle_tail_ = true;
  }
  // unknown names: ignored
}

RoleMask PetRig::roles() const {
  RoleMask m = 0;
  if (set_)
    for (int r = 0; r < R_COUNT; r++)
      if (set_->parts[r].img) m |= roleBit(r);
  return m;
}

// ---- slots -------------------------------------------------------------------------
void PetRig::setSlotRole(Slot s, int role) {
  if (slot_role_[s] == role) return;
  lv_image_set_src(slot_[s], src(role));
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
  float sx = scale, sy = scale * sy_mul;
  lv_obj_t* o = slot_[s];
  Placed& l = last_[s];
  int32_t rot = 0;
  if (motion_on_ && motion_.upsideDown) {   // half a turn about the pet's centre
    cx = 2.f * piv_x_ - cx;
    cy = 2.f * piv_y_ - cy;
    rot = 1800;
  }
  const int32_t zx = (int32_t)lroundf(sx * 256.f), zy = (int32_t)lroundf(sy * 256.f);
  int32_t x, y;
  if (rot) {   // turn (and scale) about the image's own centre, nearest-neighbour; the box stays unscaled
    x = (int32_t)floorf(cx - d.w * 0.5f + 0.5f);
    y = (int32_t)floorf(cy - d.h * 0.5f + 0.5f);
    if (!l.centre || l.pw != d.w || l.ph != d.h) {
      lv_image_set_pivot(o, d.w / 2, d.h / 2);
      lv_image_set_antialias(o, false);
      l.centre = true; l.pw = d.w; l.ph = d.h;
    }
  } else {
    x = (int32_t)floorf(cx - d.w * sx * 0.5f + 0.5f);
    y = (int32_t)floorf(cy - d.h * sy * 0.5f + 0.5f);
    if (l.centre) {
      // Untwist before moving the pivot: a pivot change while still turned would swing the image
      // about its corner for a moment and invalidate a mirrored box far from the pet.
      if (l.rot) { lv_image_set_rotation(o, 0); l.rot = 0; }
      lv_image_set_pivot(o, 0, 0);
      lv_image_set_antialias(o, antialias);
      l.centre = false; l.pw = l.ph = 0;
    }
  }
  if (rot != l.rot) { lv_image_set_rotation(o, rot); l.rot = rot; }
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
    const int32_t bx = l.centre ? l.x + (d.w - w) / 2 : l.x, by = l.centre ? l.y + (d.h - h) / 2 : l.y;
    if (x >= bx && x < bx + w && y >= by && y < by + h) return true;
  }
  return false;
}

// ---- per-frame update ------------------------------------------------------------------
void PetRig::update(const RigInput& in) {
  if (!set_ || !visible_ || !root_) return;
  const PartSet& p = *set_;
  const Expression& x = expr_;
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
  // The phase advances by dt so a slower expression never jumps.
  // A motion (trick) pauses it: its poses are held still, and each bob step is a head redraw.
  const float period = BREATH_MS * 100.f / (x.breathPct ? x.breathPct : 100);
  if (!motion_on_) breath_ph_ += dt / period;
  breath_ph_ -= floorf(breath_ph_);
  const float bob = roundf((1.f - cosf(breath_ph_ * 6.2831853f)) * 0.5f * BREATH_PX);

  // Excited hop: a quick 3 px arc when the look starts.
  if (hop_pending_) { hop_pending_ = false; hop_t0_ = now ? now : 1; }
  float hop = 0.f;
  if (hop_t0_) {
    const uint32_t e = now - hop_t0_;
    if (e < HOP_MS) hop = roundf(sinf((float)e / HOP_MS * 3.1415927f) * HOP_PX);
    else hop_t0_ = 0;
  }

  // Rig space = the grown-up canvas. Feet are pinned to the screen (a motion
  // offsets the whole pet), the neck rides on the (scaled) body, and the face
  // hangs off the neck.
  const Motion& mo = motion_;
  const bool mon = motion_on_;
  const float feet_x = (float)(feet_x_ + (mon ? mo.dx : 0));
  const float feet_y = (float)(feet_y_ + (mon ? mo.dy : 0));
  const float neck_x = feet_x + (p.neckX - p.feetX) * sb;
  const float neck_y = feet_y + (p.neckY - p.feetY) * sb;

  // Gaze: finger (held POINTER_HOLD_MS after it lifts), else the animation
  // target, else centre. An expression that doesn't follow looks ahead.
  if (in.pointer) {
    ptr_seen_ = true;
    ptr_x_ = in.px;
    ptr_y_ = in.py;
    ptr_ms_ = now;
  }
  const bool finger = ptr_seen_ && (in.pointer || (uint32_t)(now - ptr_ms_) < POINTER_HOLD_MS);
  // An animation watching its prop shows the open pupils and follows it.
  const bool watching = in.watch && in.has_target;
  const bool follow = x.follow || watching;
  float tx = 0.f, ty = 0.f;
  if (follow && (finger || in.has_target)) {
    const int32_t gx = finger ? ptr_x_ : in.tx, gy = finger ? ptr_y_ : in.ty;
    const PartDef& pl = p.parts[R_PUPIL_L];
    const PartDef& pr = p.parts[R_PUPIL_R];
    const float eye_mid_x = (pl.x + pl.w * 0.5f + pr.x + pr.w * 0.5f) * 0.5f;
    const float eye_mid_y = (pl.y + pl.h * 0.5f + pr.y + pr.h * 0.5f) * 0.5f;
    const float ex = neck_x + (eye_mid_x - p.neckX) * sh;
    const float ey = neck_y + (eye_mid_y - p.neckY) * sh;
    tx = clampf((gx - ex) / LOOK_SPAN_X, -1.f, 1.f);
    ty = clampf((gy - ey) / LOOK_SPAN_Y, -1.f, 1.f);
  } else if (follow && idle_look_) {
    tx = (float)idle_look_;   // idle glance to one side (happy2)
  }
  if (mon && mo.look) { tx = (float)mo.look; ty = 0.f; }   // a trick's glance
  // During a motion the eyes jump with the pose (no smoothing: one redraw per pose change).
  const float k = mon ? 1.f : 1.f - expf(-dt / (LOOK_SMOOTH_MS * (x.slowLook ? SLOW_LOOK_MUL : 1.f)));
  look_x_ += (tx - look_x_) * k;
  look_y_ += (ty - look_y_) * k;

  // Placement context for show(): head leans toward the target + the bob,
  // sits lower for a sad / sagging look, hops when excited.
  body_x_ = feet_x;
  body_y_ = feet_y;
  const float lean_x = p.leanPx > 0 ? (float)p.leanPx : HEAD_LEAN_X;
  head_x_ = neck_x + roundf(look_x_ * lean_x) * sh;
  head_y_ = neck_y + (roundf(look_y_ * HEAD_LEAN_Y) - bob + x.headDrop - hop + idle_head_dy_) * sh;
  if (mon) {   // the trick's head offsets, whole pixels at any scale
    head_x_ += roundf(mo.headDx * sh);
    head_y_ += roundf(mo.headDy * sh);
    // The pet's centre: halfway between the feet and the top of the head.
    const float head_top = head_y_ + (p.parts[R_HEAD].y - p.neckY) * sh;
    piv_x_ = feet_x;
    piv_y_ = roundf((feet_y + head_top) * 0.5f);
  }
  sb_ = sb;
  sh_ = sh;

  const bool kicking = body_role_ >= 0 && has(body_role_);
  show(S_BODY, kicking ? body_role_ : R_BODY, 0, 0, sb, 1.f);
  setTint(x.tint && p.sickRecolor.opa > 0);
  show(S_HEAD, R_HEAD, 0, 0, sh, 1.f);

  // A trick's eye cue (shut > wink > star; shut is the blink below). Star eyes stand in for the
  // expression's eyes; the wink shuts only the left eye. A set without the part skips the cue.
  const bool m_wink = mon && !mo.shut && mo.wink && has(R_CLOSED_L);
  const bool m_star = mon && !mo.shut && !m_wink && mo.star && has(R_EYES_STAR_L) && has(R_EYES_STAR_R);
  const int eye_l = m_star ? R_EYES_STAR_L : x.eyeL, eye_r = m_star ? R_EYES_STAR_R : x.eyeR;

  // Blink: open -> half (squashed pupils) -> closed arcs -> half -> open, ~0.2 s.
  // Only the open pupils blink; drawn-in eye sets stay as drawn.
  const bool pupils = watching || eye_l < 0 || eye_r < 0;
  int blink = 0;
  if (in.force_blink >= 0) {
    blink = in.force_blink;
  } else if (mon && mo.shut) {
    blink = 2;   // squeezed shut (the closed arcs)
  } else if (pupils && (x.blink || watching)) {
    if (!blinking_ && (blink_now_ || (int32_t)(now - next_blink_) >= 0)) { blinking_ = true; blink_now_ = false; blink_t0_ = now; }
    if (blinking_) {
      const uint32_t e = now - blink_t0_;
      if (e < 50) blink = 1;
      else if (e < 150) blink = 2;
      else if (e < 200) blink = 1;
      else {
        blinking_ = false;
        rng_ = rng_ * 1103515245u + 12345u;
        const uint32_t r = (rng_ >> 16) % 100;
        const uint32_t gap = r < 20 ? 250 : 2200 + r * 30;   // sometimes a double blink
        next_blink_ = now + gap * (x.blinkPct ? x.blinkPct : 100) / 100;
      }
    }
  }

  if (pupils) {
    // Pupils: whole-pixel travel, each eye clamped to its measured patch room.
    const float lx = roundf(look_x_ * LOOK_PX), ly = roundf(look_y_ * LOOK_PX);
    const float squash = blink == 1 ? 0.45f : 1.f;
    const struct { Slot slot; int pupil, closed; const int8_t* range; bool wink; } eyes[2] = {
        {S_EYE_L, R_PUPIL_L, R_CLOSED_L, p.lookL, m_wink}, {S_EYE_R, R_PUPIL_R, R_CLOSED_R, p.lookR, false}};
    for (const auto& e : eyes) {
      if ((blink == 2 || e.wink) && has(e.closed)) {
        show(e.slot, e.closed, 0, 0, se, 1.f);
      } else {
        const float ox = clampf(lx, -(float)e.range[0], (float)e.range[1]);
        const float oy = clampf(ly, -(float)e.range[2], (float)e.range[3]);
        show(e.slot, e.pupil, ox, oy, se, squash);
      }
    }
  } else {
    // Drawn-in eyes stay put on the face (the head lean still follows). Eye
    // regions cover the head's patch, so they scale with the head; the closed
    // arcs scale like the pupils they replace.
    // A trick's shut eyes (shut > wink > star > the expression's) take the drawn-in eyes too, so
    // bow / peekaboo / flip shut an excited pet's eyes; a set without the arcs keeps its eyes.
    const bool shut = mon && mo.shut;
    const int fixed[2] = {shut && has(R_CLOSED_L) ? (int)R_CLOSED_L : m_wink ? (int)R_CLOSED_L : eye_l,
                          shut && has(R_CLOSED_R) ? (int)R_CLOSED_R : eye_r};
    const Slot slots[2] = {S_EYE_L, S_EYE_R};
    for (int i = 0; i < 2; i++) {
      const bool arc = fixed[i] == R_CLOSED_L || fixed[i] == R_CLOSED_R;
      show(slots[i], fixed[i], 0, 0, arc ? se : sh, 1.f);
    }
  }

  // Mouth: open while a finger is down on the pet itself, else the expression's.
  // An animation's cue (the chomp) wins over the touch; a trick's tongue / "O" replace the
  // expression's mouth; idle or a trick may swap the smile for the grin.
  const bool open = in.force_mouth >= 0 ? in.force_mouth == 1
                                        : (x.mouthOnTouch && in.pressed && contains(in.px, in.py));
  int mouth = has(x.mouth) ? x.mouth : R_MOUTH_SMILE;
  if (in.force_mouth == 2) mouth = R_MOUTH_SMILE;
  else if (open && has(R_MOUTH_OPEN)) mouth = R_MOUTH_OPEN;
  else if (mon && mo.tongue && has(R_MOUTH_TONGUE)) mouth = R_MOUTH_TONGUE;
  else if (mon && mo.mouthO && has(R_MOUTH_O)) mouth = R_MOUTH_O;
  else if ((idle_grin_ || (mon && mo.grin)) && mouth == R_MOUTH_SMILE && has(R_MOUTH_GRIN)) mouth = R_MOUTH_GRIN;
  show(S_MOUTH, mouth, 0, 0, sh, 1.f);

  // Extras: each overlay role has its own slot (z-order, design D8).
  static const struct { int role; Slot slot; } EXTRA_SLOTS[] = {
      {R_DIRT_BODY, S_DIRT_BODY}, {R_BOOK, S_BOOK},
      {R_SICK_FACE, S_SICK_FACE}, {R_DIRT_FACE, S_DIRT_FACE}, {R_SWEAT, S_SWEAT},
      {R_SLEEP_GEAR, S_SLEEP_GEAR}, {R_FLY, S_FLY}};
  for (const auto& es : EXTRA_SLOTS) {
    bool on = false;
    for (int i = 0; i < EXPR_MAX_EXTRAS; i++) on |= x.extras[i] == es.role;
    if (!on) { hideSlot(es.slot); continue; }
    const PartDef& d = p.parts[es.role];
    const float s = d.attach == PART_ATTACH_HEAD ? sh : sb;
    float ox = 0.f, oy = 0.f;
    if (es.role == R_FLY && x.flyBuzz) {
      ox = roundf(sinf(now / 95.f) * FLY_PX_X);
      oy = roundf(sinf(now / 61.f + 1.3f) * FLY_PX_Y);
    }
    show(es.slot, es.role, ox, oy, s, 1.f);
  }
  // Tail (behind the body). At rest: R_TAIL if it was cut out of the base pose
  // (atRest). The tail tic swaps in R_TAIL_ALT if the set has it, else flicks a
  // resting tail by its tic offset, else shows a tic-only tail (the panda's
  // tail_left overlay). A kick body carries its own tail, so a resting or
  // alternative tail hides during the kick.
  {
    const bool rest_tail = has(R_TAIL) && p.parts[R_TAIL].atRest;
    int role = -1;
    float ox = 0.f, oy = 0.f;
    const bool flick = idle_tail_ || (mon && mo.tail);
    if (flick && has(R_TAIL_ALT)) {
      role = R_TAIL_ALT;
    } else if (flick && has(R_TAIL)) {
      role = R_TAIL;
      if (rest_tail) {
        const PartDef& d = p.parts[R_TAIL];
        ox = d.ticDx;
        oy = d.ticDy;
        if (!d.ticDx && !d.ticDy) ox = -TAIL_TIC_PX;
      }
    } else if (rest_tail) {
      role = R_TAIL;
    }
    if (kicking && (role == R_TAIL_ALT || (role == R_TAIL && rest_tail))) role = -1;
    if (role < 0) hideSlot(S_TAIL);
    else show(S_TAIL, role, ox, oy, p.parts[role].attach == PART_ATTACH_HEAD ? sh : sb, 1.f);
  }

  // Ears and crest (behind the head). Resting ones always show; the ear tic
  // moves them to their tic offset and back. A tic-only crest (cut from the
  // ears_up pose) shows only during the tic.
  static const struct { int role; Slot slot; } APPENDAGES[] = {
      {R_EAR_L, S_EAR_L}, {R_EAR_R, S_EAR_R}, {R_CREST, S_CREST}};
  for (const auto& a : APPENDAGES) {
    if (!has(a.role)) { hideSlot(a.slot); continue; }
    const PartDef& d = p.parts[a.role];
    const float s = d.attach == PART_ATTACH_HEAD ? sh : sb;
    if (idle_ear_ || (mon && mo.ears)) {
      float ox = d.ticDx, oy = d.ticDy;
      if (!d.ticDx && !d.ticDy && d.atRest) oy = -EAR_TIC_PX;
      show(a.slot, a.role, ox, oy, s, 1.f);
    } else if (d.atRest) {
      show(a.slot, a.role, 0, 0, s, 1.f);
    } else {
      hideSlot(a.slot);
    }
  }
}

// The Sick skin tint (PartSet.sickRecolor) on the body, head and appendage
// slots; eyes, mouths and extras keep their colours. LVGL recolors per draw
// chunk with a small temporary buffer (no per-frame big malloc).
void PetRig::setTint(bool on) {
  if (on == tinted_ || !root_) return;
  tinted_ = on;
  static const Slot SKIN[] = {S_TAIL, S_BODY, S_EAR_L, S_EAR_R, S_CREST, S_HEAD};
  for (Slot s : SKIN) {
    if (on) {
      lv_obj_set_style_image_recolor(slot_[s], lv_color_hex(set_->sickRecolor.rgb), 0);
      lv_obj_set_style_image_recolor_opa(slot_[s], set_->sickRecolor.opa, 0);
    } else {
      lv_obj_set_style_image_recolor_opa(slot_[s], LV_OPA_TRANSP, 0);
    }
  }
}

bool PetRig::anchors(RigAnchors& a) const {
  if (!set_ || !visible_) return false;
  // Upside down (the flip's top) there is no head top to hang things on: the worn gift and the
  // other anchor users hide / fall back for that one held pose.
  if (motion_on_ && motion_.upsideDown) return false;
  const Placed& h = last_[S_HEAD];
  if (!h.vis || h.sx == INT32_MIN) return false;
  const PartSet& p = *set_;
  const PartDef& hd = p.parts[R_HEAD];
  const int32_t w = hd.w * h.sx / 256;
  a.headHalfW = w / 2;
  a.headX = h.x + w / 2;
  a.headY = h.y;
  // The mouth's spot is the smile's centre, carried by the head like show() does.
  const PartDef& m = p.parts[R_MOUTH_SMILE];
  a.mouthX = (int32_t)lroundf(head_x_ + (m.x + m.w * 0.5f - p.neckX) * sh_);
  a.mouthY = (int32_t)lroundf(head_y_ + (m.y + m.h * 0.5f - p.neckY) * sh_);
  a.feetX = feet_x_;
  a.feetY = feet_y_;
  return true;
}
