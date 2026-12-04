#include "ui/fx.h"

#include <stdio.h>
#include <string.h>

#include "render/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"

namespace fx {

namespace {

constexpr int SCR_W = 320;
constexpr int BAR_BOTTOM = 28;     // the 26 px top bar + 2 px air
constexpr int BTN_TOP = 192;       // the action-bar hit row starts at 196

uint32_t s_now = 0;
uint32_t s_rng = 0x2545F491u;
uint32_t s_pausedAt = 0;
bool s_paused = false;
HeadAnchorFn s_anchor = nullptr;

uint32_t rnd() { s_rng = s_rng * 1664525u + 1013904223u; return s_rng >> 8; }
int rndRange(int lo, int hi) { return hi <= lo ? lo : lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }

// ease curves from LVGL's bezier helper (t, result in 0..1024; overshoot goes past 1024)
int32_t easeOut(uint32_t t, uint32_t d) { return lv_bezier3(t >= d ? 1024 : (int32_t)(t * 1024 / d), 0, 900, 950, 1024); }
int32_t easeIn(uint32_t t, uint32_t d) { return lv_bezier3(t >= d ? 1024 : (int32_t)(t * 1024 / d), 0, 50, 100, 1024); }
int32_t overshoot(uint32_t t, uint32_t d) { return lv_bezier3(t >= d ? 1024 : (int32_t)(t * 1024 / d), 0, 600, 1300, 1024); }

// ------------------------------------------------------------------ particles
constexpr int POOL = 8;
constexpr int PSIZE = 12;

struct Slot {
  lv_obj_t* img;
  bool used, shown, ambient;
  Particle kind;
  Motion motion;
  const lv_image_dsc_t* src;
  int16_t x0, y0, dx, dy;
  uint32_t t0;
  uint16_t delay, life;
  int16_t lastX, lastY;
  uint8_t lastOpa;
};
Slot s_slot[POOL];
bool s_built = false;

const lv_image_dsc_t* iconFor(Particle k) {
  switch (k) {
    case Particle::Heart: return &icon_p_heart;
    case Particle::Star:  return &icon_p_star;
    case Particle::Spark: return &icon_p_spark;
    case Particle::Flake: return &icon_p_flake;
    case Particle::Petal: return &icon_p_petal;
    default:              return &icon_p_leaf;
  }
}

Motion autoMotion(Particle k) {
  switch (k) {
    case Particle::Heart:
    case Particle::Star:  return Motion::Rise;
    case Particle::Spark: return Motion::Twinkle;
    default:              return Motion::Fall;
  }
}

void release(Slot& s) {
  if (s.shown) { lv_obj_add_flag(s.img, LV_OBJ_FLAG_HIDDEN); s.shown = false; }
  s.used = false;
}

Slot* take(bool ambient) {
  for (int i = 0; i < POOL; i++) if (!s_slot[i].used) return &s_slot[i];
  if (ambient) return nullptr;                       // ambient only ever uses free slots
  for (int i = 0; i < POOL; i++) if (s_slot[i].ambient) { release(s_slot[i]); return &s_slot[i]; }
  return nullptr;
}

int16_t sinAmp(uint32_t t, uint32_t period, int amp) {   // sway: amp * sin(2 pi t / period)
  return (int16_t)(((int32_t)lv_trigo_sin((int16_t)((t % period) * 360 / period)) * amp) / 32768);
}

// Ambient emitter (seasons, D9): while on, a new drifting particle is added every
// AMB_EVERY_MS up to AMB_MAX live ones. It only ever uses FREE slots, and a burst
// evicts ambient ones, so the cap of 8 holds and care bursts always show.
constexpr int AMB_MAX = 6;
constexpr uint32_t AMB_EVERY_MS = 700;
bool s_ambOn = false;
Particle s_ambKind = Particle::Flake;
Motion s_ambMotion = Motion::Fall;
uint32_t s_ambNext = 0;

void spawnAmbient() {
  int live = 0;
  for (int i = 0; i < POOL; i++) if (s_slot[i].used && s_slot[i].ambient) live++;
  if (live >= AMB_MAX) return;
  Slot* s = take(true);
  if (!s) return;
  s->used = true; s->ambient = true;
  s->kind = s_ambKind; s->motion = s_ambMotion;
  s->x0 = (int16_t)rndRange(8, SCR_W - 8);
  s->dx = (int16_t)rndRange(-14, 14);
  if (s_ambMotion == Motion::Up) { s->y0 = (int16_t)rndRange(150, 190); s->dy = (int16_t)-rndRange(100, 140); s->life = (uint16_t)rndRange(3200, 4200); }
  else                           { s->y0 = BAR_BOTTOM; s->dy = (int16_t)rndRange(130, 165); s->life = (uint16_t)rndRange(4200, 5400); }
  s->t0 = s_now;
  s->delay = 0;
  if (s->src != iconFor(s_ambKind)) { s->src = iconFor(s_ambKind); lv_image_set_src(s->img, s->src); }
}

// Ambient particles move together on a fixed cadence, not every frame: each moving
// particle is its own invalidated area (a scene pass each), so six drifting flakes
// moving every frame cost more than the rest of the idle scene (frame-time-regression).
constexpr uint32_t AMB_STEP_MS = 66;
uint32_t s_ambStepAt = 0;

void tickParticles() {
  if (s_ambOn && (int32_t)(s_now - s_ambNext) >= 0) { s_ambNext = s_now + AMB_EVERY_MS; spawnAmbient(); }
  const bool ambStep = (int32_t)(s_now - s_ambStepAt) >= 0;
  if (ambStep) s_ambStepAt = s_now + AMB_STEP_MS;
  for (int i = 0; i < POOL; i++) {
    Slot& s = s_slot[i];
    if (!s.used) continue;
    const int32_t el = (int32_t)(s_now - s.t0) - (int32_t)s.delay;
    if (el < 0) continue;                            // still waiting its turn (hidden)
    if (el >= (int32_t)s.life) { release(s); continue; }
    if (s.ambient && s.shown && !ambStep) continue;  // between ambient steps: stay put
    const uint32_t t = (uint32_t)el;
    const int32_t p = (int32_t)(t * 1000 / s.life);  // 0..999
    int x = s.x0, y = s.y0;
    int opa = 255;
    switch (s.motion) {
      case Motion::Rise: {                           // ease-out drift to (dx, dy)
        const int32_t e = easeOut(t, s.life);
        x += (int)((int32_t)s.dx * e / 1024);
        y += (int)((int32_t)s.dy * e / 1024);
        break;
      }
      case Motion::Fall:                             // slow sway downward
        x += s.dx * sinAmp(t, 2600, 100) / 100;
        y += (int)((int32_t)s.dy * p / 1000);
        break;
      case Motion::Up:                               // slow rise with a little sway
        x += sinAmp(t, 3000, 4);
        y += (int)((int32_t)s.dy * p / 1000);
        break;
      case Motion::Twinkle:                          // in place: pop up, then fade
        opa = p < 300 ? 255 * p / 300 : 255;
        break;
      default: break;
    }
    if (p > 700) opa = opa * (1000 - (int)p) / 300;   // fade the last 30% (plain image opa: no layer)
    if (opa < 0) opa = 0;
    if (!s.shown) { lv_obj_remove_flag(s.img, LV_OBJ_FLAG_HIDDEN); s.shown = true; s.lastX = s.lastY = -9999; s.lastOpa = 0; }
    if (x != s.lastX || y != s.lastY) { lv_obj_set_pos(s.img, x - PSIZE / 2, y - PSIZE / 2); s.lastX = (int16_t)x; s.lastY = (int16_t)y; }
    if ((uint8_t)opa != s.lastOpa) { lv_obj_set_style_image_opa(s.img, (lv_opa_t)opa, 0); s.lastOpa = (uint8_t)opa; }
  }
}

// --------------------------------------------------------------------- bubble
constexpr uint32_t SAY_MS = 2500;
constexpr uint32_t POP_MS = 200;
constexpr int POP_PX = 6;
constexpr int TAIL_W = 8, TAIL_H = 10;
constexpr int SAY_CHARS = 18;

lv_obj_t* s_bub = nullptr;
lv_obj_t* s_bubIcon = nullptr;
lv_obj_t* s_bubLbl = nullptr;
lv_obj_t* s_tail = nullptr;
bool s_say = false, s_tailRight = false;
uint32_t s_sayT0 = 0;
int s_bw = 0, s_bh = 0;
int s_lastAx = -9999, s_lastAy = -9999, s_lastHw = -9999;
int8_t s_popY = 127;
char s_sayText[48];

void tailDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  lv_area_t a;
  lv_obj_get_coords(static_cast<lv_obj_t*>(lv_event_get_target(e)), &a);
  const int midY = (a.y1 + a.y2) / 2;
  if (s_tailRight) draw::fillTriangle(dc, a.x1, a.y1, a.x1, a.y2, a.x2, midY, 0xFFFF);   // points right
  else             draw::fillTriangle(dc, a.x2, a.y1, a.x2, a.y2, a.x1, midY, 0xFFFF);   // points left
}

void headAnchor(int& x, int& y, int& hw) {
  if (s_anchor && s_anchor(x, y, hw)) return;
  x = 200; y = 60; hw = 0;                           // no pet drawn: a sensible spot, never off-screen
}

void placeBubble(int ax, int ay, int hw) {
  s_lastAx = ax; s_lastAy = ay; s_lastHw = hw;
  const int w = s_bw, h = s_bh;
  int x = ax + hw + TAIL_W;                          // beside the head on the right (the tail fills the gap)
  s_tailRight = false;
  if (x + w > SCR_W - 2) { x = ax - hw - TAIL_W - w; s_tailRight = true; }   // mirror to the left
  if (x > SCR_W - 2 - w) x = SCR_W - 2 - w;
  if (x < 2) x = 2;
  int y = ay - 6;
  if (y > BTN_TOP - h) y = BTN_TOP - h;
  if (y < BAR_BOTTOM) y = BAR_BOTTOM;
  lv_obj_set_pos(s_bub, x, y);
  int ty = ay + 4 - TAIL_H / 2;                      // the tail aims at the head's top, inside the bubble's edge
  if (ty < y + 3) ty = y + 3;
  if (ty > y + h - TAIL_H - 3) ty = y + h - TAIL_H - 3;
  lv_obj_set_pos(s_tail, s_tailRight ? x + w : x - TAIL_W, ty);
  lv_obj_invalidate(s_tail);
}

void hideBubble() {
  s_say = false;
  if (!s_bub) return;
  lv_obj_add_flag(s_bub, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(s_tail, LV_OBJ_FLAG_HIDDEN);
}

void setPop(int v) {
  if (v == s_popY) return;
  s_popY = (int8_t)v;
  lv_obj_set_style_translate_y(s_bub, v, 0);
  lv_obj_set_style_translate_y(s_tail, v, 0);
}

void tickBubble() {
  if (!s_say) return;
  const uint32_t t = s_now - s_sayT0;
  if (t >= SAY_MS) { hideBubble(); return; }
  int ax, ay, hw;
  headAnchor(ax, ay, hw);
  if (ax != s_lastAx || ay != s_lastAy || hw != s_lastHw) placeBubble(ax, ay, hw);   // only when the head moved
  setPop((int)(POP_PX * (1024 - overshoot(t, POP_MS)) / 1024));   // +6 -> 0, with a small bounce past it
}

// --------------------------------------------------------------------- banner
constexpr int Q_N = 3;
constexpr int TEXT_MAX = 48;
constexpr int PILL_MAX_W = 300;                      // outer width cap: wraps to two lines, stays on-screen
constexpr int PILL_PAD_X = 14, PILL_PAD_Y = 6, PILL_RIM = 3;
constexpr int BANNER_Y = 80;
constexpr uint32_t ENTER_MS = 350, EXIT_MS = 250;

struct Req { char text[TEXT_MAX + 1]; Burst burst; uint16_t hold; };
enum BState : uint8_t { B_IDLE, B_ENTER, B_HOLD, B_EXIT };

Req s_q[Q_N];
uint8_t s_qHead = 0, s_qCount = 0;                   // s_q[s_qHead] is the current one while not idle
BState s_bs = B_IDLE;
uint32_t s_bT0 = 0;
lv_obj_t* s_pill = nullptr;
lv_obj_t* s_pillLbl = nullptr;
int s_pillW = 0, s_pillH = 0, s_pillY = -999;

void setPillY(int y) {
  if (y == s_pillY) return;
  s_pillY = y;
  lv_obj_set_y(s_pill, y);
}

void startBanner() {
  const Req& r = s_q[s_qHead];
  lv_point_t sz;
  lv_text_get_size(&sz, r.text, theme::font20(), 0, 0, PILL_MAX_W - 2 * PILL_PAD_X, LV_TEXT_FLAG_NONE);
  lv_label_set_text(s_pillLbl, r.text);
  lv_obj_set_size(s_pillLbl, sz.x + 2, sz.y);
  lv_obj_set_pos(s_pillLbl, 0, 0);
  s_pillW = sz.x + 2 + 2 * PILL_PAD_X;
  s_pillH = sz.y + 2 * PILL_PAD_Y + PILL_RIM;
  lv_obj_set_size(s_pill, s_pillW, s_pillH);
  lv_obj_set_x(s_pill, (SCR_W - s_pillW) / 2);
  s_pillY = -999;
  setPillY(-(s_pillH + 4));
  lv_obj_remove_flag(s_pill, LV_OBJ_FLAG_HIDDEN);
  s_bs = B_ENTER;
  s_bT0 = s_now;
  switch (r.burst) {
    case Burst::Hearts: burst(Particle::Heart, SCR_W / 2, BANNER_Y + s_pillH, 6, 110); break;
    case Burst::Stars:  burst(Particle::Star, SCR_W / 2, BANNER_Y + s_pillH, 6, 110); break;
    case Burst::Sparks: burst(Particle::Spark, SCR_W / 2, BANNER_Y + s_pillH / 2, 6, 140); break;
    default: break;
  }
}

void endBanner() {
  lv_obj_add_flag(s_pill, LV_OBJ_FLAG_HIDDEN);
  s_bs = B_IDLE;
  s_qHead = (uint8_t)((s_qHead + 1) % Q_N);
  if (s_qCount) s_qCount--;
  if (s_qCount) startBanner();
}

void tickBanner() {
  if (s_bs == B_IDLE) return;
  const uint32_t t = s_now - s_bT0;
  const int off = -(s_pillH + 4);
  if (s_bs == B_ENTER) {
    if (t >= ENTER_MS) { s_bs = B_HOLD; s_bT0 = s_now; setPillY(BANNER_Y); return; }
    setPillY(off + (int)((int32_t)(BANNER_Y - off) * overshoot(t, ENTER_MS) / 1024));
  } else if (s_bs == B_HOLD) {
    if (t >= s_q[s_qHead].hold) { s_bs = B_EXIT; s_bT0 = s_now; }
  } else {
    if (t >= EXIT_MS) { endBanner(); return; }
    setPillY(BANNER_Y + (int)((int32_t)(off - BANNER_Y) * easeIn(t, EXIT_MS) / 1024));
  }
}

}  // namespace

// ------------------------------------------------------------------------ API
void build(lv_obj_t* parent) {
  if (s_built) return;
  s_built = true;
  for (int i = 0; i < POOL; i++) {
    Slot& s = s_slot[i];
    s.img = lv_image_create(parent);
    s.src = &icon_p_heart;
    lv_image_set_src(s.img, s.src);
    lv_obj_set_flag(s.img, LV_OBJ_FLAG_CLICKABLE, false);
    lv_obj_add_flag(s.img, LV_OBJ_FLAG_HIDDEN);
    s.used = s.shown = s.ambient = false;
  }
  // speech bubble: white card = 16 px picture + clipped text, flex row; the tail is its sibling
  s_bub = lv_obj_create(parent);
  lv_obj_remove_style_all(s_bub);
  lv_obj_add_style(s_bub, &theme::bubble, 0);
  lv_obj_set_size(s_bub, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(s_bub, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(s_bub, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(s_bub, 4, 0);
  lv_obj_set_scrollable(s_bub, false);
  lv_obj_set_flag(s_bub, LV_OBJ_FLAG_CLICKABLE, false);
  s_bubIcon = lv_image_create(s_bub);
  lv_image_set_src(s_bubIcon, &icon_need_hunger_16);
  s_bubLbl = lv_label_create(s_bub);
  lv_label_set_text(s_bubLbl, "");
  lv_obj_add_flag(s_bub, LV_OBJ_FLAG_HIDDEN);
  s_tail = draw::obj(parent, 0, 0, TAIL_W, TAIL_H, tailDraw);
  lv_obj_add_flag(s_tail, LV_OBJ_FLAG_HIDDEN);
}

void buildBanner(lv_obj_t* screen) {
  s_pill = lv_obj_create(screen);
  lv_obj_remove_style_all(s_pill);
  lv_obj_add_style(s_pill, &theme::banner, 0);
  lv_obj_set_size(s_pill, 40, 30);
  lv_obj_set_scrollable(s_pill, false);
  lv_obj_set_flag(s_pill, LV_OBJ_FLAG_CLICKABLE, false);   // taps fall through to the buttons below
  s_pillLbl = lv_label_create(s_pill);
  lv_label_set_long_mode(s_pillLbl, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_style_text_align(s_pillLbl, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(s_pillLbl, "");
  lv_obj_add_flag(s_pill, LV_OBJ_FLAG_HIDDEN);
}

void setAmbient(bool on, Particle kind, Motion m) {
  if (on == s_ambOn && kind == s_ambKind && (m == s_ambMotion || m == Motion::Auto)) return;
  if (s_built) for (int i = 0; i < POOL; i++) if (s_slot[i].used && s_slot[i].ambient) release(s_slot[i]);   // a new season starts clean
  s_ambOn = on;
  s_ambKind = kind;
  s_ambMotion = m == Motion::Auto ? autoMotion(kind) : m;
  s_ambNext = s_now;
}

void seed(uint32_t s) { s_rng = s ? s : 0x2545F491u; }
void setHeadAnchor(HeadAnchorFn fn) { s_anchor = fn; }

void burst(Particle kind, int x, int y, uint8_t n, uint8_t spread, Motion m) {
  if (!s_built) return;
  if (m == Motion::Auto) m = autoMotion(kind);
  for (uint8_t i = 0; i < n; i++) {
    Slot* s = take(false);
    if (!s) break;                                   // pool full of bursts: skip the rest
    s->used = true; s->ambient = false;
    s->kind = kind; s->motion = m;
    s->x0 = (int16_t)(x + rndRange(-(int)spread / 2, (int)spread / 2));
    s->y0 = (int16_t)y;
    s->dx = (int16_t)rndRange(-(int)spread / 3, (int)spread / 3);
    s->dy = m == Motion::Rise ? (int16_t)-rndRange(40, 90) : m == Motion::Twinkle ? 0 : (int16_t)rndRange(60, 120);
    s->t0 = s_now;
    s->delay = (uint16_t)(i * 90 + rndRange(0, 60));
    s->life = m == Motion::Twinkle ? 550 : 1000;
    if (s->src != iconFor(kind)) { s->src = iconFor(kind); lv_image_set_src(s->img, s->src); }
  }
}

void say(const lv_image_dsc_t* icon, const char* text) {
  if (!s_built) return;
  if (icon) lv_image_set_src(s_bubIcon, icon);
  // clip to 18 characters (code points, never mid-UTF-8)
  int n = 0, i = 0;
  if (text) {
    while (text[i] && n < SAY_CHARS && i < (int)sizeof(s_sayText) - 4) {
      const unsigned char c = (unsigned char)text[i];
      const int len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
      for (int k = 0; k < len && text[i]; k++) { s_sayText[i] = text[i]; i++; }
      n++;
    }
  }
  s_sayText[i] = 0;
  lv_label_set_text(s_bubLbl, s_sayText);
  if (i) lv_obj_remove_flag(s_bubLbl, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s_bubLbl, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(s_bub, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(s_tail, LV_OBJ_FLAG_HIDDEN);
  lv_obj_update_layout(s_bub);                       // once per say(): the size for the clamp
  s_bw = lv_obj_get_width(s_bub);
  s_bh = lv_obj_get_height(s_bub);
  s_say = true;
  s_sayT0 = s_now;
  s_popY = 127;
  int ax, ay, hw;
  headAnchor(ax, ay, hw);
  placeBubble(ax, ay, hw);
  setPop(POP_PX);
}

bool speaking() { return s_say; }

void banner(const char* text, Burst b, uint16_t holdMs) {
  if (!s_pill || !text) return;
  if (s_qCount >= Q_N) { printf("[fx] banner queue full: \"%s\"\n", text); return; }
  Req& r = s_q[(s_qHead + s_qCount) % Q_N];
  strncpy(r.text, text, TEXT_MAX);
  r.text[TEXT_MAX] = 0;
  // never end on half a UTF-8 sequence after the byte cut
  for (int i = (int)strlen(r.text) - 1, back = 0; i >= 0 && back < 3; i--, back++) {
    const unsigned char c = (unsigned char)r.text[i];
    if (c < 0x80) break;
    if (c >= 0xC0) { const int len = c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4; if ((int)strlen(r.text) - i < len) r.text[i] = 0; break; }
  }
  r.burst = b;
  r.hold = holdMs;
  s_qCount++;
  if (s_bs == B_IDLE && !s_paused) startBanner();
}

void tick(uint32_t now) {
  s_now = now;
  if (!s_built || s_paused) return;
  if (s_bs == B_IDLE && s_qCount) startBanner();
  tickParticles();
  tickBubble();
  tickBanner();
}

void pause(bool on, uint32_t now) {
  if (on == s_paused) return;
  if (on) { s_pausedAt = now; s_paused = true; return; }
  s_paused = false;
  const uint32_t d = now - s_pausedAt;               // shift every timeline by the time spent paused
  for (int i = 0; i < POOL; i++) if (s_slot[i].used) s_slot[i].t0 += d;
  s_sayT0 += d;
  s_bT0 += d;
  s_ambNext += d;
  s_ambStepAt += d;
  s_now = now;
}

void clear() {
  if (!s_built) return;
  for (int i = 0; i < POOL; i++) if (s_slot[i].used) release(s_slot[i]);
  hideBubble();
  if (s_pill) lv_obj_add_flag(s_pill, LV_OBJ_FLAG_HIDDEN);
  s_bs = B_IDLE;
  s_qCount = 0;
}

int activeParticles() {
  int n = 0;
  for (int i = 0; i < POOL; i++) if (s_slot[i].used) n++;
  return n;
}

}  // namespace fx
