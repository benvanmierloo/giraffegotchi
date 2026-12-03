#include "draw.h"

namespace draw {

static inline int mn(int a, int b) { return a < b ? a : b; }
static inline int mx(int a, int b) { return a > b ? a : b; }

DrawCtx ctx(lv_event_t* e) {
  DrawCtx dc;
  dc.layer = lv_event_get_layer(e);
  dc.clip  = dc.layer->_clip_area;
  return dc;
}

lv_color_t col(uint16_t c) {
  const uint8_t r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
  return lv_color_make((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
}

bool visible(const DrawCtx& dc, int x, int y, int w, int h) {
  return w > 0 && h > 0 && x <= dc.clip.x2 && x + w - 1 >= dc.clip.x1 &&
         y <= dc.clip.y2 && y + h - 1 >= dc.clip.y1;
}

static void rect(DrawCtx& dc, int x, int y, int w, int h, int radius, uint16_t c, bool fill) {
  if (!visible(dc, x, y, w, h)) return;
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.radius = radius;
  if (fill) { d.bg_color = col(c); d.bg_opa = LV_OPA_COVER; d.border_width = 0; }
  else      { d.bg_opa = LV_OPA_TRANSP; d.border_color = col(c); d.border_width = 1; d.border_opa = LV_OPA_COVER; }
  const lv_area_t a = { x, y, x + w - 1, y + h - 1 };
  lv_draw_rect(dc.layer, &d, &a);
}

void fillRect(DrawCtx& dc, int x, int y, int w, int h, uint16_t c) { rect(dc, x, y, w, h, 0, c, true); }
void pixel(DrawCtx& dc, int x, int y, uint16_t c) { rect(dc, x, y, 1, 1, 0, c, true); }
void fillCircle(DrawCtx& dc, int cx, int cy, int r, uint16_t c) {
  rect(dc, cx - r, cy - r, 2 * r + 1, 2 * r + 1, LV_RADIUS_CIRCLE, c, true);
}
void circle(DrawCtx& dc, int cx, int cy, int r, uint16_t c) {
  rect(dc, cx - r, cy - r, 2 * r + 1, 2 * r + 1, LV_RADIUS_CIRCLE, c, false);
}
void fillEllipse(DrawCtx& dc, int cx, int cy, int rx, int ry, uint16_t c) {
  rect(dc, cx - rx, cy - ry, 2 * rx + 1, 2 * ry + 1, LV_RADIUS_CIRCLE, c, true);
}

void fillTriangle(DrawCtx& dc, int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
  const int lx = mn(x0, mn(x1, x2)), ly = mn(y0, mn(y1, y2));
  if (!visible(dc, lx, ly, mx(x0, mx(x1, x2)) - lx + 1, mx(y0, mx(y1, y2)) - ly + 1)) return;
  lv_draw_triangle_dsc_t d;
  lv_draw_triangle_dsc_init(&d);
  d.p[0].x = x0; d.p[0].y = y0;
  d.p[1].x = x1; d.p[1].y = y1;
  d.p[2].x = x2; d.p[2].y = y2;
  d.color = col(c);
  d.opa = LV_OPA_COVER;
  lv_draw_triangle(dc.layer, &d);
}

void line(DrawCtx& dc, int x0, int y0, int x1, int y1, uint16_t c) {
  const int lx = mn(x0, x1), ly = mn(y0, y1);
  if (!visible(dc, lx, ly, mx(x0, x1) - lx + 1, mx(y0, y1) - ly + 1)) return;
  // Pixel-exact Bresenham, emitted as straight runs (one rect per run): matches
  // the old TFT drawLine, so a 1px sway step is a crisp 1px step. (lv_draw_line
  // is anti-aliased: a grass tip moving 1px only shifted a faint blend.)
  const bool steep = (y1 - y0 < 0 ? y0 - y1 : y1 - y0) > (x1 - x0 < 0 ? x0 - x1 : x1 - x0);
  if (steep) { int t; t = x0; x0 = y0; y0 = t; t = x1; x1 = y1; y1 = t; }
  if (x0 > x1) { int t; t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
  const int dx = x1 - x0, dy = y1 > y0 ? y1 - y0 : y0 - y1, ys = y1 > y0 ? 1 : -1;
  int err = dx / 2, y = y0, runStart = x0;
  for (int x = x0; x <= x1; x++) {
    err -= dy;
    const bool step = err < 0;
    if (step || x == x1) {   // close the run [runStart, x] on row y
      if (steep) rect(dc, y, runStart, 1, x - runStart + 1, 0, c, true);
      else       rect(dc, runStart, y, x - runStart + 1, 1, 0, c, true);
      runStart = x + 1;
    }
    if (step) { y += ys; err += dx; }
  }
}

lv_obj_t* obj(lv_obj_t* parent, int x, int y, int w, int h, lv_event_cb_t drawCb) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_flag(o, LV_OBJ_FLAG_SCROLLABLE, false);
  lv_obj_set_flag(o, LV_OBJ_FLAG_CLICKABLE, false);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  if (drawCb) lv_obj_add_event_cb(o, drawCb, LV_EVENT_DRAW_MAIN, nullptr);
  return o;
}

void show(lv_obj_t* o, bool on) {
  if (o && lv_obj_is_hidden(o) == on) lv_obj_set_hidden(o, !on);
}

}  // namespace draw
