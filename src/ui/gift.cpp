#include "ui/gift.h"

#include "core/life.h"
#include "render/draw.h"

namespace gift {

namespace {

lv_obj_t* s_obj = nullptr;
HeadAnchorFn s_anchor = nullptr;
uint8_t s_worn = 0;
uint32_t s_popAt = 0;
bool s_popping = false;
// What the draw callback needs (screen coords): head top-centre and the scaled unit.
int s_ax = 0, s_ay = 0, s_hw = 16;
constexpr int POP_MS = 350;

// Local units: the head's half-width is 32 units; y grows downward from the head's top.
inline int U(int v) { return v * s_hw / 32; }
constexpr int DY = 6;   // the head anchor is the ear tops: the shapes sit on the crown a little lower

void tri(DrawCtx& dc, int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
  draw::fillTriangle(dc, s_ax + U(x0), s_ay + U(y0 + DY), s_ax + U(x1), s_ay + U(y1 + DY), s_ax + U(x2), s_ay + U(y2 + DY), c);
}
void rect(DrawCtx& dc, int x, int y, int w, int h, uint16_t c) {
  draw::fillRect(dc, s_ax + U(x), s_ay + U(y + DY), U(w) < 1 ? 1 : U(w), U(h) < 1 ? 1 : U(h), c);
}
void disc(DrawCtx& dc, int x, int y, int r, uint16_t c) {
  draw::fillCircle(dc, s_ax + U(x), s_ay + U(y + DY), U(r) < 1 ? 1 : U(r), c);
}

// RGB565 literals.
constexpr uint16_t PINK = 0xFADA, PINK_D = 0xC10E, GOLD = 0xFEA0, GOLD_D = 0xCD40, GEM = 0x5C1F,
                   RED = 0xE8A5, WHITE = 0xFFFF, CREAM = 0xF7BE, BLUE = 0x4A9F, BLUE_D = 0x2A5A, GREY = 0xC618;

void drawGift(lv_event_t* e) {
  if (!s_worn || s_hw < 4) return;
  DrawCtx dc = draw::ctx(e);
  switch (s_worn) {
    case life::GIFT_BOW:                      // a bow on the right of the crown
      tri(dc, 14, 2, 3, -6, 3, 10, PINK);
      tri(dc, 14, 2, 25, -6, 25, 10, PINK);
      disc(dc, 14, 2, 4, PINK_D);
      break;
    case life::GIFT_STAR:                     // a star clip on the left
      tri(dc, -16, -9, -22, 3, -10, 3, GOLD);
      tri(dc, -16, 7, -22, -3, -10, -3, GOLD);
      disc(dc, -16, -1, 2, GOLD_D);
      break;
    case life::GIFT_TIARA:                    // gold band with three points and a gem
      tri(dc, -15, 3, -7, 3, -11, -9, GOLD);
      tri(dc, -6, 3, 6, 3, 0, -14, GOLD);
      tri(dc, 7, 3, 15, 3, 11, -9, GOLD);
      rect(dc, -16, 1, 32, 5, GOLD);
      rect(dc, -16, 5, 32, 1, GOLD_D);
      disc(dc, 0, -3, 2, GEM);
      break;
    case life::GIFT_SWEATBAND:                // a red band across the forehead
      rect(dc, -23, 10, 46, 7, RED);
      rect(dc, -23, 12, 46, 2, WHITE);
      break;
    case life::GIFT_NIGHTCAP:                 // a drooping blue cap with a pompom
      tri(dc, -20, 5, 20, 5, 32, -4, BLUE);
      tri(dc, -20, 5, 20, 5, 6, -18, BLUE);
      rect(dc, -21, 2, 42, 5, CREAM);
      disc(dc, 32, -4, 5, WHITE);
      rect(dc, -12, -4, 4, 3, BLUE_D);
      break;
    case life::GIFT_CHEF:                     // a tall white hat: puffs on a band
      disc(dc, -10, -12, 10, GREY);
      disc(dc, 10, -12, 10, GREY);
      disc(dc, 0, -18, 11, GREY);
      disc(dc, -10, -12, 9, WHITE);
      disc(dc, 10, -12, 9, WHITE);
      disc(dc, 0, -18, 10, WHITE);
      rect(dc, -14, -12, 28, 15, WHITE);
      rect(dc, -14, 1, 28, 3, GREY);
      break;
    default: break;
  }
}

}  // namespace

void build(lv_obj_t* parent) {
  s_obj = draw::obj(parent, 0, 0, 8, 8, drawGift);
  lv_obj_add_flag(s_obj, LV_OBJ_FLAG_HIDDEN);
}

void setHeadAnchor(HeadAnchorFn fn) { s_anchor = fn; }

void wear(uint8_t giftBit, uint32_t now, bool pop) {
  s_worn = giftBit;
  s_popping = pop && giftBit;
  s_popAt = now;
  if (s_obj && !giftBit) draw::show(s_obj, false);
}

uint8_t worn() { return s_worn; }

void tick(uint32_t now) {
  if (!s_obj) return;
  int x = 0, y = 0, hw = 0;
  if (!s_worn || !s_anchor || !s_anchor(x, y, hw) || hw < 4) {
    draw::show(s_obj, false);
    return;
  }
  // Pop-on: grow with a little overshoot (0 -> 1.25 -> 1.0) from the loop clock.
  int scale256 = 256;
  if (s_popping) {
    const uint32_t t = now - s_popAt;
    const uint32_t up = POP_MS * 6 / 10;
    if (t >= POP_MS) s_popping = false;
    else if (t < up) scale256 = (int)(320 * t / up);
    else scale256 = 320 - (int)(64 * (t - up) / (POP_MS - up));
  }
  const int ehw = hw * scale256 / 256;
  // The box covers the widest shape (the cap's pompom to +37 units, the chef hat up to -28).
  const int bx = x - ehw * 28 / 32 - 2, by = y - ehw * 24 / 32 - 2;
  const int bw = ehw * 70 / 32 + 4, bh = ehw * 50 / 32 + 4;
  const bool changed = bx != lv_obj_get_x(s_obj) || by != lv_obj_get_y(s_obj) || bw != lv_obj_get_width(s_obj) ||
                       bh != lv_obj_get_height(s_obj) || ehw != s_hw || x != s_ax || y != s_ay;
  s_ax = x; s_ay = y; s_hw = ehw;
  if (changed) {
    lv_obj_set_pos(s_obj, bx, by);
    lv_obj_set_size(s_obj, bw, bh);
    lv_obj_invalidate(s_obj);
  }
  draw::show(s_obj, true);
}

}  // namespace gift
