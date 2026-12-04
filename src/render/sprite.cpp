#include "sprite.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <PNGdec.h>
#include "../species/registry.h"

namespace {

PNG      png;
File     s_file;
uint8_t* g_dst   = nullptr;
int      g_w = 0, g_h = 0;
bool     g_alpha = true;
uint16_t g_key = 0, g_fill = 0;
const int MAX_W = 320;   // panel width: no on-screen sprite row is wider

void* pOpen(const char* p, int32_t* sz) {
  s_file = LittleFS.open(p, "r");
  if (!s_file) return nullptr;
  *sz = (int32_t)s_file.size();
  return &s_file;
}
void pClose(void* h) { if (h) static_cast<File*>(h)->close(); }
int32_t pRead(PNGFILE* f, uint8_t* b, int32_t n) {
  File* x = static_cast<File*>(f->fHandle);
  const int32_t r = (int32_t)x->read(b, n);
  f->iPos = (int32_t)x->position();
  return r;
}
int32_t pSeek(PNGFILE* f, int32_t pos) {
  File* x = static_cast<File*>(f->fHandle);
  if (!x->seek(pos)) return -1;
  f->iPos = pos;
  return pos;
}

int pDraw(PNGDRAW* d) {
  uint16_t line[MAX_W];
  if (d->iWidth != g_w || d->iWidth > MAX_W || d->y >= g_h) return 0;   // never overrun the target
  png.getLineAsRGB565(d, line, PNG_RGB565_LITTLE_ENDIAN, 0xffffffff);   // LVGL-native byte order
  if (d->y == 0) g_key = line[0];
  uint16_t* c = reinterpret_cast<uint16_t*>(g_dst) + (size_t)d->y * g_w;
  if (g_alpha) {
    uint8_t* a = g_dst + (size_t)g_w * g_h * 2 + (size_t)d->y * g_w;
    for (int x = 0; x < g_w; x++) { c[x] = line[x]; a[x] = (line[x] == g_key) ? 0 : 255; }
  } else {
    for (int x = 0; x < g_w; x++) c[x] = (line[x] == g_key) ? g_fill : line[x];
  }
  return 1;
}

// One decode at a time (single static PNG + File).
bool run(const char* path, uint8_t* dst, size_t cap, bool alpha, uint16_t fill, lv_image_dsc_t* dsc) {
  if (!dst) return false;
  if (png.open(path, pOpen, pClose, pRead, pSeek, pDraw) != PNG_SUCCESS) {
    Serial.printf("[png] %s: open failed (missing on FS?)\n", path);
    return false;
  }
  g_w = png.getWidth(); g_h = png.getHeight();
  if (g_w <= 0 || g_h <= 0) {   // PNGdec "opens" a missing file as 0x0: that's a miss, not an empty sprite
    png.close();
    Serial.printf("[png] %s: open failed (missing on FS?)\n", path);
    return false;
  }
  const size_t need = (size_t)g_w * g_h * (alpha ? 3 : 2);
  if (need > cap || g_w > MAX_W) {
    png.close();
    Serial.printf("[png] %s: %dx%d needs %u B > %u B buffer\n", path, g_w, g_h, (unsigned)need, (unsigned)cap);
    return false;
  }
  g_dst = dst; g_alpha = alpha; g_fill = fill;
  const int rc = png.decode(nullptr, 0);
  png.close();
  if (rc != PNG_SUCCESS) { Serial.printf("[png] %s: decode error %d\n", path, rc); return false; }
  if (dsc) {
    memset(dsc, 0, sizeof(*dsc));
    dsc->header.magic  = LV_IMAGE_HEADER_MAGIC;
    dsc->header.cf     = alpha ? LV_COLOR_FORMAT_RGB565A8 : LV_COLOR_FORMAT_RGB565;
    dsc->header.w      = g_w;
    dsc->header.h      = g_h;
    dsc->header.stride = g_w * 2;
    dsc->data_size     = need;
    dsc->data          = dst;
  }
  return true;
}

const char* emotionPose(Emotion e) {
  switch (e) {
    case Emotion::Hungry:  return "hungry";
    case Emotion::Sad:     return "sad";
    case Emotion::Excited: return "excited";
    case Emotion::Sleepy:  return "sleepy";
    case Emotion::Sick:    return "sick";
    case Emotion::Reading: return "reading";
    case Emotion::Thirsty: return "thirsty";
    case Emotion::Bored:   return "bored";
    case Emotion::Dirty:   return "dirty";
    case Emotion::Grumpy:  return "sad";     // placeholder until pet-parts-rig maps a real grumpy face
    case Emotion::Happy:
    default:               return "happy";
  }
}

}  // namespace

namespace sprite {

bool alloc(SpriteBuf& s, int w, int h) {
  release(s);
  const size_t n = (size_t)w * h * 3;
  s.data = static_cast<uint8_t*>(malloc(n));
  s.cap = s.data ? n : 0;
  return s.data != nullptr;
}

void release(SpriteBuf& s) {
  if (s.img) lv_image_set_src(s.img, nullptr);
  free(s.data);
  s.data = nullptr; s.cap = 0; s.path[0] = 0;
  memset(&s.dsc, 0, sizeof(s.dsc));
}

void bind(SpriteBuf& s, lv_obj_t* img) {
  s.img = img;
  if (img && s.dsc.data) lv_image_set_src(img, &s.dsc);
}

bool decode(SpriteBuf& s, const char* path) {
  if (!run(path, s.data, s.cap, true, 0, &s.dsc)) return false;
  strncpy(s.path, path, sizeof(s.path) - 1);
  s.path[sizeof(s.path) - 1] = 0;
  lv_image_cache_drop(&s.dsc);
  if (s.img) lv_image_set_src(s.img, &s.dsc);   // same pointer: refreshes size + invalidates
  return true;
}

bool decodePose(SpriteBuf& s, const char* pose) {
  char path[40];
  snprintf(path, sizeof(path), "%s/%s.png", activeSpecies().assetFolder, pose);
  return decode(s, path);
}

bool decodeEmotion(SpriteBuf& s, Emotion e) { return decodePose(s, emotionPose(e)); }

bool reload(SpriteBuf& s) {
  if (!s.path[0]) return false;
  char path[40];
  memcpy(path, s.path, sizeof(path));
  return decode(s, path);
}

bool decodeOpaque(uint8_t* dst, size_t cap, const char* path, uint16_t fill, lv_image_dsc_t* dsc) {
  return run(path, dst, cap, false, fill, dsc);
}

}  // namespace sprite
