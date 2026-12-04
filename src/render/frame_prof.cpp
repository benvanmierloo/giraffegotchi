#ifdef DEBUG_KEYS
#include "frame_prof.h"

#include <Arduino.h>
#include <lvgl.h>
#include "src/display/lv_display_private.h"   // inv_areas / inv_area_joined / inv_p (read-only)
#include "src/core/lv_obj_draw_private.h"      // lv_obj_get_layer_type

namespace frame_prof {

namespace {

constexpr uint32_t WINDOW_MS = 3000;
constexpr int MAX_OBJ = 160;
constexpr int MAX_RECT = 32;

struct ObjStat { lv_obj_t* obj; uint32_t t0, us, calls; };
struct RectStat { int16_t x1, y1, x2, y2; uint32_t n; };

ObjStat s_obj[MAX_OBJ];
int s_nObj = 0;
RectStat s_rect[MAX_RECT];
int s_nRect = 0;
uint32_t s_rectOverflow = 0;

bool s_on = false, s_hooked = false;
uint32_t s_winT0 = 0;
// per refresh
uint32_t s_t0 = 0, s_tRender = 0, s_flushT0 = 0, s_flushUs = 0;
bool s_drew = false;
// per window
uint32_t s_frames = 0, s_totUs = 0, s_layUs = 0, s_flUs = 0, s_areas = 0, s_px = 0, s_rawInv = 0, s_maxUs = 0;
uint32_t s_selfSumUs = 0;   // the objects' self time summed over this refresh (for the unattributed share)
uint32_t s_selfTot = 0;
uint32_t s_fullFrames = 0;  // refreshes that drew the whole screen (e.g. the 32-area buffer overflowed)
// One refresh's raw invalidations, captured once per window (what asked for the redraw).
constexpr int MAX_RAW = 120;
lv_area_t s_raw[MAX_RAW];
int s_nRaw = 0, s_rawTotal = 0, s_capState = 0;   // 0 idle, 1 armed, 2 capturing, 3 captured
int s_capAreas = 0;

void addRect(const lv_area_t& a) {
  for (int i = 0; i < s_nRect; i++) {
    RectStat& r = s_rect[i];
    if (r.x1 == a.x1 && r.y1 == a.y1 && r.x2 == a.x2 && r.y2 == a.y2) { r.n++; return; }
  }
  if (s_nRect < MAX_RECT) s_rect[s_nRect++] = {(int16_t)a.x1, (int16_t)a.y1, (int16_t)a.x2, (int16_t)a.y2, 1};
  else s_rectOverflow++;
}

void onDisp(lv_event_t* e) {
  if (!s_on) return;
  lv_display_t* d = static_cast<lv_display_t*>(lv_event_get_target(e));
  switch (lv_event_get_code(e)) {
    case LV_EVENT_INVALIDATE_AREA:
      s_rawInv++;
      if (s_capState == 2) {
        if (s_nRaw < MAX_RAW) s_raw[s_nRaw++] = *static_cast<lv_area_t*>(lv_event_get_param(e));
        s_rawTotal++;
      }
      break;
    case LV_EVENT_REFR_START: s_t0 = micros(); s_drew = false; s_flushUs = 0; s_selfSumUs = 0; break;
    case LV_EVENT_RENDER_START:
      s_drew = true;
      s_tRender = micros();
      if (s_capState == 2) { s_capState = 3; s_capAreas = 0; }
      for (uint32_t i = 0; i < d->inv_p; i++) {
        if (d->inv_area_joined[i]) continue;
        if (s_capState == 3 && s_capAreas >= 0) s_capAreas++;
        if (lv_area_get_width(&d->inv_areas[i]) == 320 && lv_area_get_height(&d->inv_areas[i]) == 240) s_fullFrames++;
        s_areas++;
        s_px += lv_area_get_size(&d->inv_areas[i]);
        addRect(d->inv_areas[i]);
      }
      break;
    case LV_EVENT_FLUSH_START: s_flushT0 = micros(); break;
    case LV_EVENT_FLUSH_FINISH: s_flushUs += micros() - s_flushT0; break;
    case LV_EVENT_REFR_READY:
      if (s_drew) {
        const uint32_t us = micros() - s_t0;
        s_frames++;
        s_totUs += us;
        if (us > s_maxUs) s_maxUs = us;
        s_layUs += s_tRender - s_t0;
        s_flUs += s_flushUs;
        s_selfTot += s_selfSumUs;
      }
      if (s_capState == 3 && s_capAreas >= 0) s_capAreas = -s_capAreas - 1;   // freeze the count
      if (s_capState == 1) { s_capState = 2; s_nRaw = s_rawTotal = 0; }
      break;
    default: break;
  }
}

void onObj(lv_event_t* e) {
  if (!s_on) return;
  ObjStat& o = s_obj[(intptr_t)lv_event_get_user_data(e)];
  switch (lv_event_get_code(e)) {
    case LV_EVENT_DRAW_MAIN_BEGIN:
    case LV_EVENT_DRAW_POST_BEGIN: o.t0 = micros(); break;
    case LV_EVENT_DRAW_MAIN_END:
    case LV_EVENT_DRAW_POST_END: {
      const uint32_t d = micros() - o.t0;
      o.us += d;
      s_selfSumUs += d;
      if (lv_event_get_code(e) == LV_EVENT_DRAW_MAIN_END) o.calls++;
      break;
    }
    default: break;
  }
}

lv_obj_tree_walk_res_t hookOne(lv_obj_t* obj, void*) {
  if (s_nObj >= MAX_OBJ) return LV_OBJ_TREE_WALK_END;
  // Only the big objects (the hooks slow every event they see): full-screen layers, the bars.
  if (lv_obj_get_width(obj) * lv_obj_get_height(obj) < 40 * 40) return LV_OBJ_TREE_WALK_NEXT;
  const int i = s_nObj++;
  s_obj[i] = {obj, 0, 0, 0};
  void* ud = (void*)(intptr_t)i;
  lv_obj_add_event_cb(obj, onObj, LV_EVENT_DRAW_MAIN_BEGIN, ud);
  lv_obj_add_event_cb(obj, onObj, LV_EVENT_DRAW_MAIN_END, ud);
  lv_obj_add_event_cb(obj, onObj, LV_EVENT_DRAW_POST_BEGIN, ud);
  lv_obj_add_event_cb(obj, onObj, LV_EVENT_DRAW_POST_END, ud);
  return LV_OBJ_TREE_WALK_NEXT;
}

int indexOf(lv_obj_t* o) {
  for (int i = 0; i < s_nObj; i++) if (s_obj[i].obj == o) return i;
  return -1;
}

const char* kind(lv_obj_t* o) {
  const lv_obj_class_t* c = lv_obj_get_class(o);
  if (c == &lv_image_class) return "img";
  if (c == &lv_label_class) return "lbl";
  if (c == &lv_obj_class) return "obj";
  return "other";
}

void hook() {
  lv_display_t* d = lv_display_get_default();
  if (!d) return;
  const lv_event_code_t codes[] = {LV_EVENT_INVALIDATE_AREA, LV_EVENT_REFR_START, LV_EVENT_RENDER_START,
                                   LV_EVENT_FLUSH_START, LV_EVENT_FLUSH_FINISH, LV_EVENT_REFR_READY};
  for (lv_event_code_t c : codes) lv_display_add_event_cb(d, onDisp, c, nullptr);
  lv_obj_tree_walk(lv_screen_active(), hookOne, nullptr);
  lv_obj_tree_walk(lv_layer_top(), hookOne, nullptr);
  s_hooked = true;
  Serial.printf("[prof] hooked %d objects\n", s_nObj);
}

void resetWindow(uint32_t now) {
  s_frames = s_totUs = s_layUs = s_flUs = s_areas = s_px = s_rawInv = s_maxUs = s_selfTot = s_fullFrames = 0;
  s_capState = 1;
  s_nRect = 0;
  s_rectOverflow = 0;
  for (int i = 0; i < s_nObj; i++) s_obj[i].us = s_obj[i].calls = 0;
  s_winT0 = now;
}

void report() {
  const uint32_t f = s_frames ? s_frames : 1;
  const uint32_t renderUs = s_totUs - s_layUs - s_flUs;
  Serial.printf("[prof] %u frames: %.1f ms avg (max %.1f) = layout %.1f + render %.1f + flush %.1f | "
                "self-draw %.1f, other %.1f | areas %.2f/frame, %u px/frame, raw inv %.1f/frame\n",
                (unsigned)s_frames, s_totUs / 1000.f / f, s_maxUs / 1000.f, s_layUs / 1000.f / f,
                renderUs / 1000.f / f, s_flUs / 1000.f / f, s_selfTot / 1000.f / f,
                ((int32_t)renderUs - (int32_t)s_selfTot) / 1000.f / f, s_areas / (float)f, (unsigned)(s_px / f),
                s_rawInv / (float)f);
  // the 8 most frequent areas
  for (int k = 0; k < 8; k++) {
    int best = -1;
    for (int i = 0; i < s_nRect; i++) if (s_rect[i].n && (best < 0 || s_rect[i].n > s_rect[best].n)) best = i;
    if (best < 0) break;
    const RectStat& r = s_rect[best];
    Serial.printf("[prof]   area %d,%d %dx%d  x%u\n", r.x1, r.y1, r.x2 - r.x1 + 1, r.y2 - r.y1 + 1, (unsigned)r.n);
    s_rect[best].n = 0;
  }
  if (s_rectOverflow) Serial.printf("[prof]   (+%u areas not tabled)\n", (unsigned)s_rectOverflow);
  Serial.printf("[prof]   full-screen refreshes: %u\n", (unsigned)s_fullFrames);
  if (s_capState == 3) {
    Serial.printf("[prof]   one refresh: %d raw invalidations -> %d areas:", s_rawTotal, -s_capAreas - 1);
    for (int i = 0; i < s_nRaw; i++)
      Serial.printf(" %d,%d %dx%d;", (int)s_raw[i].x1, (int)s_raw[i].y1, (int)lv_area_get_width(&s_raw[i]),
                    (int)lv_area_get_height(&s_raw[i]));
    Serial.println();
  }
  // the 10 objects with the most self draw time
  static bool used[MAX_OBJ];
  for (int i = 0; i < s_nObj; i++) used[i] = false;
  for (int k = 0; k < 10; k++) {
    int best = -1;
    for (int i = 0; i < s_nObj; i++)
      if (!used[i] && s_obj[i].us && (best < 0 || s_obj[i].us > s_obj[best].us)) best = i;
    if (best < 0) break;
    used[best] = true;
    lv_obj_t* o = s_obj[best].obj;
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    Serial.printf("[prof]   obj #%d (%s, parent #%d) %d,%d %dx%d: %.2f ms/frame, %u draws\n", best, kind(o),
                  indexOf(lv_obj_get_parent(o)), (int)a.x1, (int)a.y1, (int)lv_area_get_width(&a),
                  (int)lv_area_get_height(&a), s_obj[best].us / 1000.f / f, (unsigned)s_obj[best].calls);
  }
}

}  // namespace

void toggle() {
  if (!s_hooked) hook();
  s_on = !s_on;
  resetWindow(millis());
  Serial.printf("[prof] %s\n", s_on ? "on" : "off");
}

void dump() {
  if (!s_hooked) hook();
  for (int i = 0; i < s_nObj; i++) {
    lv_obj_t* o = s_obj[i].obj;
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    Serial.printf("[prof] #%d %s parent #%d %d,%d %dx%d%s layer=%d\n", i, kind(o), indexOf(lv_obj_get_parent(o)),
                  (int)a.x1, (int)a.y1, (int)lv_area_get_width(&a), (int)lv_area_get_height(&a),
                  lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) ? " HIDDEN" : "", (int)lv_obj_get_layer_type(o));
  }
}

// Calibration probe ('6'): 0 off, 1 = four 1x1 areas a loop, 2 = four 40x40 areas a loop
// (far apart, so LVGL never joins them). The [rig] average with and without gives the
// cost of a scene pass and of its pixels.
int s_probe = 0;

void probe() {
  s_probe = (s_probe + 1) % 3;
  Serial.printf("[prof] probe %s\n", s_probe == 0 ? "off" : s_probe == 1 ? "4 x 1x1" : "4 x 40x40");
}

void tick(uint32_t now) {
  if (s_probe) {
    const int sz = s_probe == 1 ? 1 : 40;
    const int xs[4] = {2, 60, 240, 278};
    for (int i = 0; i < 4; i++) {
      lv_area_t a = {xs[i], 60 + (i & 1) * 50, xs[i] + sz - 1, 60 + (i & 1) * 50 + sz - 1};
      lv_obj_invalidate_area(lv_screen_active(), &a);
    }
  }
  if (!s_on || now - s_winT0 < WINDOW_MS) return;
  report();
  resetWindow(now);
}

}  // namespace frame_prof
#endif
