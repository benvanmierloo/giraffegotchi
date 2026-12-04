#include "draw.h"

#include <math.h>

#if __has_include("src/draw/lv_draw_private.h")
#include "src/draw/lv_draw_private.h"   // lv_draw_task_t (state / next): the direct-fill fast path
#define DRAW_DIRECT_FILL 1
#endif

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

#ifdef DRAW_DIRECT_FILL
// Solid fills straight into the RGB565 draw buffer. Each lv_draw_rect is a draw task
// (allocated, dispatched, freed): ~50-90 us on this board whatever its size, more with a
// radius (no circle cache: the mask is rebuilt every time), and the procedural art issues
// hundreds of small ones per area (a grass blade is ~10 runs, a drift is two pills).
// Plain rects are pixel-identical (RGB565 in, RGB565 out); pills / circles get their own
// anti-aliased edge, visually the same as LVGL's. Only taken when nothing can reorder it:
// the target is a plain RGB565 layer (no opacity, no recolor) and every task already
// queued on it has finished (without an OS the software renderer draws each task as it
// is added, so this is the norm). Otherwise the LVGL path below runs as before.
struct Target { uint8_t* data; uint32_t stride; lv_area_t buf; };

static bool target(const DrawCtx& dc, Target& t) {
  lv_layer_t* L = dc.layer;
  if (!L || !L->draw_buf || !L->draw_buf->data || L->color_format != LV_COLOR_FORMAT_RGB565 ||
      L->opa != LV_OPA_COVER || L->recolor.alpha != 0)
    return false;
  for (const lv_draw_task_t* k = L->draw_task_head; k; k = k->next)
    if (k->state != LV_DRAW_TASK_STATE_FINISHED) return false;
  // the clip (the area being drawn) must lie inside the buffer
  if (dc.clip.x1 < L->buf_area.x1 || dc.clip.x2 > L->buf_area.x2 || dc.clip.y1 < L->buf_area.y1 ||
      dc.clip.y2 > L->buf_area.y2)
    return false;
  t.data = L->draw_buf->data;
  t.stride = L->draw_buf->header.stride;
  t.buf = L->buf_area;
  return true;
}

static inline uint16_t* px(const Target& t, int x, int y) {
  return reinterpret_cast<uint16_t*>(t.data + (uint32_t)(y - t.buf.y1) * t.stride + (uint32_t)(x - t.buf.x1) * 2);
}

// a (0..255) of c over the pixel already there
static inline void blend(uint16_t* p, uint16_t c, int a) {
  if (a >= 255) { *p = c; return; }
  if (a <= 0) return;
  const uint16_t d = *p;
  const int r = ((c >> 11) * a + (d >> 11) * (255 - a)) / 255;
  const int g = (((c >> 5) & 63) * a + ((d >> 5) & 63) * (255 - a)) / 255;
  const int b = ((c & 31) * a + (d & 31) * (255 - a)) / 255;
  *p = (uint16_t)((r << 11) | (g << 5) | b);
}

static bool directFill(DrawCtx& dc, int x, int y, int w, int h, uint16_t c) {
  Target t;
  if (!target(dc, t)) return false;
  const int x0 = mx(x, dc.clip.x1), y0 = mx(y, dc.clip.y1);
  const int x1 = mn(x + w - 1, dc.clip.x2), y1 = mn(y + h - 1, dc.clip.y2);
  if (x1 < x0 || y1 < y0) return true;
  const int n = x1 - x0 + 1;
  for (int yy = y0; yy <= y1; yy++) {
    uint16_t* p = px(t, x0, yy);
    for (int i = 0; i < n; i++) p[i] = c;
  }
  return true;
}

// A rect whose radius is half its short side (draw::fillCircle / fillEllipse: a circle
// or a pill), with a one-pixel anti-aliased edge. Continuous geometry: the shape spans
// [x, x + w) x [y, y + h), the corner circles have radius rho = min(w, h) / 2.
static bool directPill(DrawCtx& dc, int x, int y, int w, int h, uint16_t c) {
  Target t;
  if (!target(dc, t)) return false;
  const int y0 = mx(y, dc.clip.y1), y1 = mn(y + h - 1, dc.clip.y2);
  const int cx0 = dc.clip.x1, cx1 = dc.clip.x2;
  const float rho = (w < h ? w : h) * 0.5f;
  const float top = y + rho, bot = y + h - rho;          // the corner centres' rows
  const float lft = x + rho, rgt = x + w - rho;          // ... and columns
  const int edge = (int)rho + 1;                          // columns per side that can be partial
  for (int yy = y0; yy <= y1; yy++) {
    const float fy = yy + 0.5f;
    const float dy = fy < top ? top - fy : fy > bot ? fy - bot : 0.f;
    // fully covered span of this row: |dx| <= sqrt((rho - 0.5)^2 - dy^2)
    const float in = rho - 0.5f;
    int fullL = x + w, fullR = x - 1;                     // empty unless the row has a solid core
    if (dy <= in) {
      const float hx = sqrtf(in * in - dy * dy);          // half-width past the corner centre
      fullL = (int)ceilf(lft - hx - 0.5f);
      fullR = (int)floorf(rgt + hx - 0.5f);
      if (fullL < x) fullL = x;
      if (fullR > x + w - 1) fullR = x + w - 1;
    }
    uint16_t* row = px(t, t.buf.x1, yy);                 // index with xx - buf.x1
    auto aa = [&](int xa, int xb) {                        // edge pixels: coverage from the nearest corner
      for (int xx = mx(xa, cx0); xx <= mn(xb, cx1); xx++) {
        const float fx = xx + 0.5f;
        const float dx = fx < lft ? lft - fx : fx > rgt ? fx - rgt : 0.f;
        const float d = sqrtf(dx * dx + dy * dy);
        blend(row + (xx - t.buf.x1), c, (int)((rho - d + 0.5f) * 255.f));
      }
    };
    if (fullL > fullR) { aa(x, x + w - 1); continue; }   // the outermost row(s): no solid core
    aa(mx(x, fullL - edge), fullL - 1);
    aa(fullR + 1, mn(x + w - 1, fullR + edge));
    for (int xx = mx(fullL, cx0); xx <= mn(fullR, cx1); xx++) row[xx - t.buf.x1] = c;
  }
  return true;
}
#endif

static void rect(DrawCtx& dc, int x, int y, int w, int h, int radius, uint16_t c, bool fill) {
  if (!visible(dc, x, y, w, h)) return;
#ifdef DRAW_DIRECT_FILL
  if (fill && radius == 0 && directFill(dc, x, y, w, h, c)) return;
  if (fill && radius == LV_RADIUS_CIRCLE && directPill(dc, x, y, w, h, c)) return;
#endif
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
