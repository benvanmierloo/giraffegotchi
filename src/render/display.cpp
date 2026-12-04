#include "display.h"
#include <Arduino.h>
#include <lvgl.h>
#include "src/display/lv_display_private.h"   // inv_areas / inv_p: coalescing (exact LVGL 9.6.0 pin)

namespace {

const int SCR_W = 320, SCR_H = 240, BUF_ROWS = 24;   // 15,360 B draw buffer
TFT_eSPI* s_tft = nullptr;
bool      s_asleep = false;
uint32_t  s_slpInAt = 0, s_slpOutAt = 0;   // millis() of the last SLPIN / SLPOUT
const uint32_t PANEL_SETTLE_MS = 120;      // ILI9341: SLPIN <-> SLPOUT spacing and the sleep-out settle

// LVGL renders little-endian RGB565; TFT_eSPI's swapBytes turns it into the
// panel's big-endian order during pushPixels (verified with RGB bars, spike 2.2).
void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  const uint32_t w = lv_area_get_width(a), h = lv_area_get_height(a);
  s_tft->startWrite();
  s_tft->setAddrWindow(a->x1, a->y1, w, h);
  s_tft->pushPixels(reinterpret_cast<uint16_t*>(px), w * h);
  s_tft->endWrite();
  lv_display_flush_ready(d);
}

uint32_t tick() { return millis(); }

// Coalesce invalidated areas as they arrive. On this board every area costs a whole
// scene pass (~1.9 ms measured with the DEBUG_KEYS '6' probe, the cost of roughly 2,000
// redrawn pixels), and LVGL only joins areas that touch. So a new area is merged into the
// pending area whose bounding box grows the least, when that adds fewer than MERGE_PX
// pixels. Near the end of LVGL's 32-slot buffer it is merged into the cheapest one
// regardless: overflowing makes LVGL redraw the whole screen (~170 ms).
// LVGL sends the area by pointer before it stores it: widening both the stored area and
// the new one makes LVGL see the new one as already covered.
constexpr int32_t MERGE_PX = 2000;
constexpr uint32_t NEAR_FULL = LV_INV_BUF_SIZE - 4;

void coalesce(lv_event_t* e) {
  lv_display_t* d = static_cast<lv_display_t*>(lv_event_get_target(e));
  lv_area_t* a = static_cast<lv_area_t*>(lv_event_get_param(e));
  if (!d || !a || d->rendering_in_progress) return;
  const int32_t sa = lv_area_get_size(a);
  int best = -1;
  int32_t bestCost = 0;
  lv_area_t bestU = *a;
  for (uint32_t i = 0; i < d->inv_p; i++) {
    const lv_area_t& b = d->inv_areas[i];
    if (a->x1 >= b.x1 && a->x2 <= b.x2 && a->y1 >= b.y1 && a->y2 <= b.y2) return;   // LVGL skips it itself
    lv_area_t u = {a->x1 < b.x1 ? a->x1 : b.x1, a->y1 < b.y1 ? a->y1 : b.y1,
                   a->x2 > b.x2 ? a->x2 : b.x2, a->y2 > b.y2 ? a->y2 : b.y2};
    const int32_t cost = (int32_t)lv_area_get_size(&u) - (int32_t)lv_area_get_size(&b) - sa;
    if (best < 0 || cost < bestCost) { best = (int)i; bestCost = cost; bestU = u; }
  }
  if (best < 0 || (bestCost >= MERGE_PX && d->inv_p < NEAR_FULL)) return;
  d->inv_areas[best] = bestU;
  *a = bestU;
}

}  // namespace

namespace display {

bool begin(TFT_eSPI& tft) {
  s_tft = &tft;
  tft.setSwapBytes(true);
  lv_init();
  lv_tick_set_cb(tick);
  void* buf = malloc(SCR_W * BUF_ROWS * 2);
  if (!buf) { Serial.println("[lvgl] draw buffer malloc FAILED"); return false; }
  lv_display_t* disp = lv_display_create(SCR_W, SCR_H);
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(disp, buf, nullptr, SCR_W * BUF_ROWS * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(disp, flush);
  lv_display_add_event_cb(disp, coalesce, LV_EVENT_INVALIDATE_AREA, nullptr);
  return true;
}

void sleep() {
  if (!s_tft || s_asleep) return;
  // D5 step 3: never cut a flush short. The flush is blocking and main calls this outside
  // lv_timer_handler, so this is a guard, not a wait that happens in practice.
  lv_display_t* d = lv_display_get_default();
  const uint32_t t0 = millis();
  while (d && (d->flushing || d->rendering_in_progress) && millis() - t0 < 200) delay(1);
  s_tft->writecommand(0x28);   // DISPOFF
  s_tft->writecommand(0x10);   // SLPIN
  delay(5);                    // 5 ms before the next command
  s_slpInAt = millis();
  s_asleep = true;
}

void wake() {
  if (!s_tft || !s_asleep) return;
  const uint32_t since = millis() - s_slpInAt;
  if (since < PANEL_SETTLE_MS) delay(PANEL_SETTLE_MS - since);   // a tap during the dark entry
  s_tft->writecommand(0x11);   // SLPOUT
  delay(5);                    // pixels (RAMWR) may follow 5 ms later
  s_slpOutAt = millis();
  s_asleep = false;
}

void on() {
  if (!s_tft) return;
  const uint32_t since = millis() - s_slpOutAt;
  if (since < PANEL_SETTLE_MS) delay(PANEL_SETTLE_MS - since);
  s_tft->writecommand(0x29);   // DISPON
}

bool asleep() { return s_asleep; }

}  // namespace display
