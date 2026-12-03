#include "display.h"
#include <Arduino.h>
#include <lvgl.h>

namespace {

const int SCR_W = 320, SCR_H = 240, BUF_ROWS = 24;   // 15,360 B draw buffer
TFT_eSPI* s_tft = nullptr;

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
  return true;
}

}  // namespace display
