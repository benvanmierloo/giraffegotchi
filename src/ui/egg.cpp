#include "ui/egg.h"

#include <math.h>

#include "core/text.h"
#include "render/draw.h"
#include "ui/theme.h"

namespace egg {

namespace {

constexpr int BOX_W = W + 20, BOX_H = H + 16;   // the draw object: the egg plus its shadow

lv_obj_t* s_root = nullptr;
lv_obj_t* s_egg = nullptr;
lv_obj_t* s_hint = nullptr;
EggLook s_look = {0xFFFF, 0x0000, EggPattern::Plain};
uint8_t s_cracks = 0;
uint16_t s_ground = 0x4469;   // the world's ground colour: the shadow is a darker shade of it
uint32_t s_wobbleAt = 0;
bool s_wobbling = false;
int s_dx = 0;
constexpr uint32_t WOBBLE_MS = 450;
constexpr int BASE_X = CX - BOX_W / 2, BASE_Y = CY - H / 2 - 4;

uint16_t mix(uint16_t a, uint16_t b, int f256) {   // a toward b
  const int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
  const int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  const int r = ar + (br - ar) * f256 / 256, g = ag + (bg - ag) * f256 / 256, bl = ab + (bb - ab) * f256 / 256;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

// Egg-local coordinates: origin at the centre, +y down. The shell is a vertical
// ellipse, wider at the bottom: half-width(y) = W/2 * sqrt(1 - t^2) * (1 + 0.10 t).
int halfWidth(int dy, int halfH, int halfW) {
  const float t = (float)dy / (float)halfH;
  if (t <= -1.f || t >= 1.f) return 0;
  return (int)(halfW * sqrtf(1.f - t * t) * (1.f + 0.10f * t) + 0.5f);
}

struct Pt { int8_t x, y; };
struct Mark { int8_t x, y, rx, ry; };

const Mark PATCHES[] = {{-22, -14, 11, 14}, {22, -14, 11, 14}, {0, 30, 17, 11}, {-26, 22, 7, 6}};
const Mark SPOTS[] = {{-20, -22, 6, 6}, {14, -32, 5, 5}, {26, 2, 7, 7}, {-8, 12, 6, 6}, {6, 40, 6, 6}, {-30, 28, 5, 5}};

// Cracks in cumulative levels; each polyline is drawn from its first point.
const Pt CRACK1[] = {{-6, -52}, {2, -42}, {-5, -34}, {4, -26}};
const Pt CRACK2[] = {{4, -26}, {-6, -16}, {3, -6}, {-9, 4}};
const Pt CRACK3[] = {{46, -4}, {33, 2}, {38, 12}, {25, 18}, {28, 28}};
const Pt CRACK4[] = {{-46, 14}, {-33, 20}, {-39, 30}, {-25, 36}};

void polyline(DrawCtx& dc, int ox, int oy, const Pt* p, int n, uint16_t c) {
  for (int i = 0; i + 1 < n; i++) {
    draw::line(dc, ox + p[i].x, oy + p[i].y, ox + p[i + 1].x, oy + p[i + 1].y, c);
    draw::line(dc, ox + p[i].x + 1, oy + p[i].y, ox + p[i + 1].x + 1, oy + p[i + 1].y, c);   // 2 px thick
  }
}

// Paint one egg centred on (ox, oy), scaled by sc (1.0 = W x H); every offset and radius scales
// with it. cracks 0..3; shadow = the ground shadow under it (the full-size egg only).
void paint(DrawCtx& dc, int ox, int oy, float sc, const EggLook& look, uint8_t cracks, bool shadow, uint16_t ground) {
  auto S = [sc](int v) { return (int)lroundf((float)v * sc); };
  auto R = [sc](int v) { const int r = (int)lroundf((float)v * sc); return r < 1 ? 1 : r; };   // radii never vanish
  const int halfH = S(H / 2), halfW = S(W / 2);
  const uint16_t base = look.base, rim = mix(look.base, 0x0000, 70), mark = look.mark;

  if (shadow) draw::fillEllipse(dc, ox, oy + halfH + 4, halfW - 2, 8, mix(ground, 0x0000, 90));

  // Shell: one rim-coloured rect and one body rect per row, only for the rows in the clip.
  const int y0 = oy - halfH, y1 = oy + halfH;
  const int ra = dc.clip.y1 > y0 ? dc.clip.y1 : y0, rb = dc.clip.y2 < y1 ? dc.clip.y2 : y1;
  const int edge = sc < 0.6f ? 1 : 2;
  for (int y = ra; y <= rb; y++) {
    const int hw = halfWidth(y - oy, halfH, halfW);
    if (hw <= 0) continue;
    draw::fillRect(dc, ox - hw, y, hw * 2, 1, rim);
    if (hw > edge) draw::fillRect(dc, ox - hw + edge, y, hw * 2 - edge * 2, 1, base);
  }

  // Pattern (every mark sits well inside the shell, so no per-pixel clipping to the shape).
  switch (look.pattern) {
    case EggPattern::Patches:
      for (const Mark& m : PATCHES) draw::fillEllipse(dc, ox + S(m.x), oy + S(m.y), R(m.rx), R(m.ry), mark);
      break;
    case EggPattern::Spots:
      for (const Mark& m : SPOTS) draw::fillCircle(dc, ox + S(m.x), oy + S(m.y), R(m.rx), mark);
      break;
    case EggPattern::Speckles:
      for (int i = 0; i < 16; i++) {            // deterministic scatter: same dots every redraw
        uint32_t h = (uint32_t)(i + 1) * 2654435761u;
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;           // mix, so the dots spread evenly
        const int dy = S((int)(h % 96) - 48);                   // -48..47, scaled
        const int hw = halfWidth(dy, halfH, halfW) - S(8);
        if (hw < 2) continue;
        const int dx = (int)((h >> 12) % (uint32_t)(hw * 2 + 1)) - hw;
        draw::fillCircle(dc, ox + dx, oy + dy, R(2), mark);
      }
      break;
    case EggPattern::Plain: break;
  }

  // Shine, upper left.
  draw::fillEllipse(dc, ox - S(22), oy - S(30), R(6), R(11), mix(base, 0xFFFF, 150));

  // Cracks: cumulative, dark.
  const uint16_t crack = mix(base, 0x0000, 190);
  if (cracks >= 1) polyline(dc, ox, oy, CRACK1, 4, crack);
  if (cracks >= 2) polyline(dc, ox, oy, CRACK2, 4, crack);
  if (cracks >= 3) { polyline(dc, ox, oy, CRACK3, 5, crack); polyline(dc, ox, oy, CRACK4, 4, crack); }
}

void eggDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  lv_area_t a;
  lv_obj_get_coords(static_cast<lv_obj_t*>(lv_event_get_target(e)), &a);
  paint(dc, a.x1 + BOX_W / 2, a.y1 + 4 + H / 2, 1.f, s_look, s_cracks, true, s_ground);
}

// The small egg of the picker tiles: the look rides in the object's user data.
void iconDraw(lv_event_t* e) {
  lv_obj_t* o = static_cast<lv_obj_t*>(lv_event_get_target(e));
  const EggLook* look = static_cast<const EggLook*>(lv_obj_get_user_data(o));
  if (!look) return;
  DrawCtx dc = draw::ctx(e);
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  const int h = a.y2 - a.y1 + 1;
  paint(dc, (a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2, (float)h / (float)H, *look, 0, false, 0);
}

}  // namespace

void build(lv_obj_t* screen) {
  s_root = lv_obj_create(screen);
  lv_obj_remove_style_all(s_root);
  lv_obj_set_pos(s_root, 0, 0);
  lv_obj_set_size(s_root, 320, 240);
  lv_obj_set_scrollable(s_root, false);
  lv_obj_set_flag(s_root, LV_OBJ_FLAG_CLICKABLE, true);   // the press target (whole screen)

  s_egg = draw::obj(s_root, BASE_X, BASE_Y, BOX_W, BOX_H, eggDraw);

  s_hint = lv_label_create(s_root);
  lv_obj_add_style(s_hint, &theme::statePill, 0);
  lv_label_set_long_mode(s_hint, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(s_hint, 280);
  lv_label_set_text(s_hint, tr(TextId::EggHint));
  lv_obj_align(s_hint, LV_ALIGN_TOP_MID, 0, 200);
  lv_obj_set_flag(s_hint, LV_OBJ_FLAG_CLICKABLE, false);

  draw::show(s_root, false);
}

lv_obj_t* drawIcon(lv_obj_t* parent, const EggLook* look, int h) {
  lv_obj_t* o = draw::obj(parent, 0, 0, h * W / H + 2, h, iconDraw);
  lv_obj_set_user_data(o, const_cast<EggLook*>(look));
  return o;
}

lv_obj_t* overlay() { return s_root; }
bool visible() { return s_root && !lv_obj_has_flag(s_root, LV_OBJ_FLAG_HIDDEN); }

void show(const EggLook& look, uint8_t cracks) {
  s_look = look;
  s_cracks = cracks > 3 ? 3 : cracks;
  s_wobbling = false;
  s_dx = 0;
  lv_obj_set_x(s_egg, BASE_X);
  relabel();
  draw::show(s_root, true);
  lv_obj_invalidate(s_egg);
}

void hide() {
  s_wobbling = false;
  draw::show(s_root, false);
}

void setGround(uint16_t c565) {
  if (c565 == s_ground) return;
  s_ground = c565;
  if (s_egg && visible()) lv_obj_invalidate(s_egg);
}

void setCracks(uint8_t level) {
  if (level > 3) level = 3;
  if (level == s_cracks) return;
  s_cracks = level;
  if (s_egg) lv_obj_invalidate(s_egg);
}

void wobble(uint32_t now) {
  s_wobbleAt = now;
  s_wobbling = true;
}

void relabel() {
  if (!s_hint) return;
  lv_label_set_text(s_hint, tr(TextId::EggHint));
  lv_obj_align(s_hint, LV_ALIGN_TOP_MID, 0, 200);
}

void tick(uint32_t now) {
  if (!s_egg || !s_wobbling) return;
  const uint32_t t = now - s_wobbleAt;
  int dx = 0;
  if (t < WOBBLE_MS) {
    const float k = 1.f - (float)t / (float)WOBBLE_MS;
    dx = (int)lroundf(7.f * k * sinf((float)t * 0.035f));
  } else {
    s_wobbling = false;
  }
  if (dx != s_dx) {
    s_dx = dx;
    lv_obj_set_x(s_egg, BASE_X + dx);
  }
}

}  // namespace egg
