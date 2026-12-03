#pragma once
#include <stdint.h>
#include <TFT_eSPI.h>

// Dirty-rect compositor (render layer). ONE off-screen canvas (320 x STRIP_H,
// 16-bit, allocated once at boot, never re-created on a species swap) replaces
// the old pet-box "sky band". Each frame:
//   1. movers update state and markDirty() their old + new rects;
//   2. renderDirty() splits every rect into strips of <= canvas height, draws
//      EVERY layer (culled by bounds) into the canvas, and pushes only that
//      sub-rect to the panel.
// So each panel pixel is written once per frame with its final value — no
// erase-then-redraw state is ever visible (clouds no longer flicker, birds no
// longer cut sky-coloured holes in clouds).
//
// Canvas x == screen x (the canvas is full width); canvas row 0 == screen row
// Clip::oy. Layers draw at (screenX, screenY - oy).
//
// Layer stack (back -> front): L0 sky/ground, L1 stars, L2 sun/moon, L3 trees,
// L4 clouds, L5 birds, L6 critters, L7 poop + grass   (scene fn, ui.cpp)
//                              L8 pet, L9 foreground composers (sprite fn, main)
namespace compositor {

struct DirtyRect { int16_t x, y, w, h; };

// The screen rect being rendered right now, plus the canvas it lands in.
struct Clip {
  int x, y, w, h;   // screen-space rect being rendered (always inside the canvas strip)
  int oy;           // screen y of canvas row 0 -> draw at (sx, sy - oy)
  uint16_t* buf;    // canvas pixels (sprite-native byte order); nullptr on the panel fallback
  int bw, bh;       // canvas width (= row stride) / height, in pixels
};

typedef void (*SceneLayerFn)(TFT_eSPI& c, const Clip& k);     // L0..L7 — primitives only
typedef void (*SpriteLayerFn)(TFT_eSprite& c, const Clip& k); // L8..L9 — needs the canvas buffer

// Allocate the canvas (logs heap before/after; degrades to shorter strips if the
// 48 KB block isn't available; logs LOUDLY if even the smallest fails).
bool begin(TFT_eSPI& tft);
bool ok();                                  // canvas allocated (false => degraded panel mode)
void setLayers(SceneLayerFn scene, SpriteLayerFn sprite);

// Queue a rect for this frame's renderDirty(). Clamped to the scene band
// (y 24..197) so a queued rect can never push over the meters or buttons.
void markDirty(int x, int y, int w, int h);
void markMoved(const DirtyRect& from, const DirtyRect& to);   // merges when cheap

// The always-dirty rect (the pet box): rendered every renderDirty(), held OUT of
// the list so overflow merging can never grow it, and never occlusion-skipped.
void setAlways(int x, int y, int w, int h);

// Render + push every queued rect (minus the occlusion rect), then the always
// rect; clears the queue. No-op while suspended.
void renderDirty(TFT_eSPI& tft);

// Render + push one rect IMMEDIATELY (the restoreBg bridge for legacy direct
// erasers + full-screen repaints). Bypasses the occlusion rect and the UI clamp.
void renderNow(TFT_eSPI& tft, int x, int y, int w, int h);

// A direct overlay (the daydream bubble) sits over this rect: queued rects skip
// it so they don't push sky over the overlay every frame. renderNow ignores it.
void setOcclusion(int x, int y, int w, int h);
void clearOcclusion();

// Full-screen modal (the picker) is up: drop marks and never push.
void suspend(bool on);

// THE hand-written canvas write. Composite `src` (sw x sh, little-endian PNG
// RGB565, screen top-left (sx,sy)) into the canvas: key-skip, byte-swap into
// sprite order, clipped to the clip rect AND the canvas AND the source bounds.
void blitKeyed(const Clip& k, const uint16_t* src, int sw, int sh, int sx, int sy, uint16_t key);

}  // namespace compositor
