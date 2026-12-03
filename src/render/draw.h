#pragma once
#include <stdint.h>
#include <lvgl.h>

// Renderer-agnostic drawing context for procedural art (design D5). Species code
// (biome tree hooks) only sees the forward-declared `struct DrawCtx` from
// species.h and these helpers, never LVGL. Coordinates are SCREEN pixels; colors
// are RGB565 (the same literals the species data uses).
//
// Every helper culls against the clip area first: LVGL calls a custom-draw
// object once per invalidated area per draw-buffer chunk, so issuing primitives
// outside the clip is pure waste (the spike measured 185 ms -> 45 ms frames).
struct DrawCtx {
  lv_layer_t* layer;
  lv_area_t   clip;   // absolute screen coords of the area being redrawn
};

namespace draw {

DrawCtx ctx(lv_event_t* e);                       // from an LV_EVENT_DRAW_MAIN event
lv_color_t col(uint16_t c565);

bool visible(const DrawCtx& dc, int x, int y, int w, int h);   // box overlaps the clip?

void fillRect(DrawCtx& dc, int x, int y, int w, int h, uint16_t c);
void pixel(DrawCtx& dc, int x, int y, uint16_t c);
void fillCircle(DrawCtx& dc, int cx, int cy, int r, uint16_t c);
void circle(DrawCtx& dc, int cx, int cy, int r, uint16_t c);              // 1px outline
void fillEllipse(DrawCtx& dc, int cx, int cy, int rx, int ry, uint16_t c); // rounded-pill approximation
void fillTriangle(DrawCtx& dc, int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c);
void line(DrawCtx& dc, int x0, int y0, int x1, int y1, uint16_t c);

// A bare, non-clickable, non-scrolling object at (x,y,w,h) under `parent`. With a
// draw callback it becomes a custom-draw object (LV_EVENT_DRAW_MAIN): the callback
// draws in screen coords inside the object's area. Objects are created ONCE (at
// boot) and only moved / shown / hidden / invalidated afterwards.
lv_obj_t* obj(lv_obj_t* parent, int x, int y, int w, int h, lv_event_cb_t drawCb = nullptr);
void show(lv_obj_t* o, bool on);   // hidden-flag toggle, no-op when unchanged

}  // namespace draw
