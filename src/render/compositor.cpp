#include "compositor.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <new>

namespace compositor {

static const int SCREEN_W = 320, SCREEN_H = 240;

// Queued rects are clamped to the scene band: above it are the meters (y<~18)
// and the kite lane, below it the button row (y>=198). Nothing in the scene
// layers lives outside it (sun box top >= ~30, lowest grass blade row 197), so a
// queued rect can never push over UI that is only redrawn on change.
static const int UI_TOP = 24, UI_BOTTOM = 198;

// Canvas strip heights to try, largest first. 75 rows = 48,000 B — the same
// block the old 150x160 band used. Shorter strips are slower (more pushes) but
// render identically, so a fragmented heap degrades speed, not correctness.
static const int STRIP_H[] = {75, 48, 32, 16, 8};

static const int MAX_DIRTY = 32;

static TFT_eSprite*  s_canvas   = nullptr;
static bool          s_ok       = false;
static int           s_canvasH  = 0;
static SceneLayerFn  s_scene    = nullptr;
static SpriteLayerFn s_sprite   = nullptr;
static DirtyRect     s_list[MAX_DIRTY];
static int           s_n        = 0;
static DirtyRect     s_occ      = {0, 0, 0, 0};
static DirtyRect     s_always   = {0, 0, 0, 0};
static bool          s_suspended = false;
static bool          s_rendering = false;   // re-entrancy guard (a layer must never render)

static void logHeap(const char* tag) {
  Serial.printf("[comp] %s: free=%u largest8bit=%u\n", tag, (unsigned)ESP.getFreeHeap(),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

bool begin(TFT_eSPI& tft) {
  if (s_ok) return true;
  logHeap("before canvas");
  if (!s_canvas) s_canvas = new (std::nothrow) TFT_eSprite(&tft);
  if (s_canvas) {
    s_canvas->setColorDepth(16);
    for (unsigned i = 0; i < sizeof(STRIP_H) / sizeof(STRIP_H[0]); i++) {
      if (s_canvas->createSprite(SCREEN_W, STRIP_H[i]) != nullptr) { s_canvasH = STRIP_H[i]; s_ok = true; break; }
    }
  }
  logHeap("after canvas");
  if (!s_ok) {
    Serial.println("[comp] !!!!!!!! CANVAS ALLOCATION FAILED — degraded panel mode: static scene, direct pet push !!!!!!!!");
  } else if (s_canvasH != STRIP_H[0]) {
    Serial.printf("[comp] WARNING: canvas degraded to %dx%d (wanted %dx%d) — slower, still correct\n",
                  SCREEN_W, s_canvasH, SCREEN_W, STRIP_H[0]);
  } else {
    Serial.printf("[comp] canvas %dx%d (%u B)\n", SCREEN_W, s_canvasH, (unsigned)(SCREEN_W * s_canvasH * 2));
  }
  return s_ok;
}

bool ok() { return s_ok; }
void setLayers(SceneLayerFn scene, SpriteLayerFn sprite) { s_scene = scene; s_sprite = sprite; }

static int area(const DirtyRect& r) { return (int)r.w * r.h; }
static bool overlaps(const DirtyRect& a, const DirtyRect& b) {
  return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
}
static bool contains(const DirtyRect& a, const DirtyRect& b) {   // a contains b
  return b.x >= a.x && b.y >= a.y && b.x + b.w <= a.x + a.w && b.y + b.h <= a.y + a.h;
}
static DirtyRect unite(const DirtyRect& a, const DirtyRect& b) {
  const int x0 = min(a.x, b.x), y0 = min(a.y, b.y);
  const int x1 = max(a.x + a.w, b.x + b.w), y1 = max(a.y + a.h, b.y + b.h);
  return { (int16_t)x0, (int16_t)y0, (int16_t)(x1 - x0), (int16_t)(y1 - y0) };
}

// Clip to [x0,x1) x [y0,y1); false if nothing is left.
static bool clipTo(int& x, int& y, int& w, int& h, int x0, int y0, int x1, int y1) {
  if (x < x0) { w -= x0 - x; x = x0; }
  if (y < y0) { h -= y0 - y; y = y0; }
  if (x + w > x1) w = x1 - x;
  if (y + h > y1) h = y1 - y;
  return w > 0 && h > 0;
}

// Add to the list: drop if already covered, absorb rects it covers, merge with an
// overlapping rect when the union costs no more than the two apart. On overflow,
// merge into the rect whose union grows least (a local bounding-box collapse).
static void addRect(DirtyRect r) {
  for (int i = 0; i < s_n;) {
    const DirtyRect& e = s_list[i];
    if (contains(e, r)) return;
    bool absorb = contains(r, e);
    if (!absorb && overlaps(e, r)) {
      const DirtyRect u = unite(e, r);
      if (area(u) <= area(e) + area(r)) { r = u; absorb = true; }
    }
    if (absorb) { s_list[i] = s_list[--s_n]; i = 0; continue; }   // r grew: re-check from the top
    i++;
  }
  if (s_n < MAX_DIRTY) { s_list[s_n++] = r; return; }
  int best = 0, bestGrow = 0x7FFFFFFF;
  for (int i = 0; i < s_n; i++) {
    const int g = area(unite(s_list[i], r)) - area(s_list[i]);
    if (g < bestGrow) { bestGrow = g; best = i; }
  }
  s_list[best] = unite(s_list[best], r);
}

void markDirty(int x, int y, int w, int h) {
  if (s_suspended) return;
  if (!clipTo(x, y, w, h, 0, UI_TOP, SCREEN_W, UI_BOTTOM)) return;
  addRect({ (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h });
}

void markMoved(const DirtyRect& from, const DirtyRect& to) {
  if (overlaps(from, to)) {
    const DirtyRect u = unite(from, to);
    if (area(u) <= area(from) + area(to)) { markDirty(u.x, u.y, u.w, u.h); return; }
  }
  markDirty(from.x, from.y, from.w, from.h);
  markDirty(to.x, to.y, to.w, to.h);
}

void setAlways(int x, int y, int w, int h) { s_always = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h }; }
void setOcclusion(int x, int y, int w, int h) { s_occ = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h }; }
void clearOcclusion() { s_occ.w = s_occ.h = 0; }

void suspend(bool on) {
  s_suspended = on;
  clearOcclusion();   // a bubble's occlusion must not outlive the modal / a swap
  s_n = 0;   // marks made before/while the modal was up are stale either way
}

// Render one screen rect: strip by strip into the canvas, push each sub-rect.
static void renderRect(TFT_eSPI& tft, int x, int y, int w, int h) {
  if (!s_scene || !clipTo(x, y, w, h, 0, 0, SCREEN_W, SCREEN_H)) return;
  if (!s_ok) {                                   // degraded: scene straight to the panel
    const Clip k = { x, y, w, h, 0, nullptr, SCREEN_W, SCREEN_H };
    tft.setViewport(x, y, w, h, false);
    s_scene(tft, k);
    tft.resetViewport();
    return;
  }
  TFT_eSprite& c = *s_canvas;
  uint16_t* buf = (uint16_t*)c.getPointer();
  for (int sy = y; sy < y + h; sy += s_canvasH) {
    const int sh = min(s_canvasH, y + h - sy);
    const Clip k = { x, sy, w, sh, sy, buf, SCREEN_W, s_canvasH };
    c.setViewport(x, 0, w, sh, false);           // primitives clip to this strip's rect
    s_scene(c, k);
    if (s_sprite) s_sprite(c, k);
    c.resetViewport();
    tft.startWrite();                            // one SPI transaction for the row-by-row push
    c.pushSprite(x, sy, x, 0, w, sh);            // only the sub-rect; canvas x == screen x
    tft.endWrite();
  }
}

// Render r minus the exclusion rects (each split leaves <= 4 pieces).
static void renderExcluding(TFT_eSPI& tft, int x, int y, int w, int h, const DirtyRect* ex, int nEx) {
  if (w <= 0 || h <= 0) return;
  const DirtyRect r = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h };
  for (int i = 0; i < nEx; i++) {
    const DirtyRect& e = ex[i];
    if (e.w <= 0 || e.h <= 0 || !overlaps(r, e)) continue;
    const int ey1 = e.y + e.h, ex1 = e.x + e.w;
    const DirtyRect* rest = ex + i + 1;
    const int nRest = nEx - i - 1;
    if (y < e.y)     renderExcluding(tft, x, y, w, e.y - y, rest, nRest);       // above
    if (y + h > ey1) renderExcluding(tft, x, ey1, w, y + h - ey1, rest, nRest); // below
    const int my0 = max(y, (int)e.y), my1 = min(y + h, ey1);
    if (x < e.x)     renderExcluding(tft, x, my0, e.x - x, my1 - my0, rest, nRest);     // left
    if (x + w > ex1) renderExcluding(tft, ex1, my0, x + w - ex1, my1 - my0, rest, nRest); // right
    return;
  }
  renderRect(tft, x, y, w, h);
}

void renderDirty(TFT_eSPI& tft) {
  if (s_suspended || s_rendering) { s_n = 0; return; }
  s_rendering = true;
  DirtyRect list[MAX_DIRTY];
  const int n = s_n;
  for (int i = 0; i < n; i++) list[i] = s_list[i];
  s_n = 0;
  // Queued rects skip the occlusion (direct overlay on top) and the always rect
  // (rendered whole below — no double push). In degraded mode the pet box is
  // excluded too: the pet is pushed directly, and fill+redraw there would flash.
  const DirtyRect ex[2] = { s_occ, s_always };
  for (int i = 0; i < n; i++) renderExcluding(tft, list[i].x, list[i].y, list[i].w, list[i].h, ex, 2);
  if (s_ok && s_always.w > 0 && s_always.h > 0) renderRect(tft, s_always.x, s_always.y, s_always.w, s_always.h);
  s_rendering = false;
}

void renderNow(TFT_eSPI& tft, int x, int y, int w, int h) {
  if (s_suspended || s_rendering) return;
  s_rendering = true;
  renderRect(tft, x, y, w, h);
  s_rendering = false;
}

void blitKeyed(const Clip& k, const uint16_t* src, int sw, int sh, int sx, int sy, uint16_t key) {
  if (!src || !k.buf || sw <= 0 || sh <= 0) return;
  // Screen-space intersection of: source rect, clip rect, canvas extent.
  const int x0 = max(max(sx, k.x), 0);
  const int x1 = min(min(sx + sw, k.x + k.w), k.bw);
  const int y0 = max(max(sy, k.y), k.oy);
  const int y1 = min(min(sy + sh, k.y + k.h), k.oy + k.bh);
  if (x0 >= x1 || y0 >= y1) return;
  // Invariants: y-sy in [0,sh), x-sx in [0,sw), y-oy in [0,bh), x in [0,bw).
  for (int y = y0; y < y1; y++) {
    const uint16_t* s = src + (size_t)(y - sy) * sw;
    uint16_t*       d = k.buf + (size_t)(y - k.oy) * k.bw;
    for (int x = x0; x < x1; x++) {
      const uint16_t p = s[x - sx];
      if (p != key) d[x] = (uint16_t)((p << 8) | (p >> 8));   // LE PNG -> sprite-native order
    }
  }
}

}  // namespace compositor
