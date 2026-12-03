#pragma once
#include <stdint.h>
#include <stddef.h>
#include <lvgl.h>
#include "../pet.h"   // Emotion

extern "C" void lv_image_cache_drop(const void* src);   // not in LVGL 9.6's public headers

// Sprites: PNGs on LittleFS (palette-64, magenta key) decoded on-device into an
// owned RGB565A8 buffer (color plane, then alpha plane) and wrapped in an
// lv_image_dsc_t (design D3). The key (the first decoded pixel, buf[0]) becomes
// alpha 0 at DECODE time; after that it's real alpha, so nothing at render time
// knows about magenta.
//
// A SpriteBuf may be bound to the lv_image that shows it: a successful decode
// then drops LVGL's cache entry, re-sets the source (picks up a new size) and
// invalidates the object. Decodes run between lv_timer_handler calls (LV_OS_NONE),
// so a rewrite can never be seen half-done.
struct SpriteBuf {
  uint8_t*       data = nullptr;
  size_t         cap  = 0;          // bytes
  lv_image_dsc_t dsc  = {};
  lv_obj_t*      img  = nullptr;    // bound lv_image (optional)
  char           path[40] = {0};    // what the buffer currently holds (for reload)
};

namespace sprite {

bool alloc(SpriteBuf& s, int w, int h);   // RGB565A8 capacity for w x h; false on OOM
void release(SpriteBuf& s);               // frees data, unbinds the source
void bind(SpriteBuf& s, lv_obj_t* img);   // show this buffer in `img`

// Decode `path` (e.g. "/panda/happy.png") as RGB565A8. False (buffer untouched
// or partial, logs [png]) if missing, undecodable or larger than the capacity.
bool decode(SpriteBuf& s, const char* path);
bool decodePose(SpriteBuf& s, const char* pose);   // "<active assetFolder>/<pose>.png"
bool decodeEmotion(SpriteBuf& s, Emotion e);
bool reload(SpriteBuf& s);                          // re-decode whatever it last held

// Opaque RGB565 decode with the key replaced by `fill` (picker icons on a flat
// tile — no alpha plane). Writes into dst (cap bytes), fills dsc.
bool decodeOpaque(uint8_t* dst, size_t cap, const char* path, uint16_t fill, lv_image_dsc_t* dsc);

}  // namespace sprite
