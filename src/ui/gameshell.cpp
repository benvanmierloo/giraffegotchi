#include "gameshell.h"
#include "theme.h"
#include "../render/draw.h"

namespace gameshell {
namespace {

constexpr int CLOSE_SZ = 44;
lv_obj_t* s_close = nullptr;
lv_obj_t* s_title = nullptr;
CloseFn   s_cb = nullptr;

constexpr uint16_t rgb565(uint32_t hex) {
  return (uint16_t)((((hex >> 16) & 0xF8) << 8) | (((hex >> 8) & 0xFC) << 3) | ((hex & 0xFF) >> 3));
}

// A white X on a deep-pink round button, drawn with lines (the fonts have no X glyph guarantee).
void closeDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  if (!draw::visible(dc, a.x1, a.y1, CLOSE_SZ, CLOSE_SZ)) return;
  const int cx = a.x1 + CLOSE_SZ / 2, cy = a.y1 + CLOSE_SZ / 2;
  draw::fillCircle(dc, cx, cy, 19, rgb565(theme::PINK_SHADOW));
  draw::fillCircle(dc, cx, cy, 18, rgb565(theme::PINK_DEEP));
  for (int d = -1; d <= 1; d++) {                                       // 3 px wide strokes
    draw::line(dc, cx - 8 + d, cy - 8, cx + 8 + d, cy + 8, 0xFFFF);
    draw::line(dc, cx - 8 + d, cy + 8, cx + 8 + d, cy - 8, 0xFFFF);
  }
}

void onClose(lv_event_t*) { if (s_cb) s_cb(); }

}  // namespace

void build(lv_obj_t* screen, CloseFn cb) {
  s_cb = cb;
  s_title = lv_label_create(screen);
  lv_obj_set_style_text_font(s_title, theme::font20(), 0);
  lv_obj_set_style_text_color(s_title, theme::col(theme::INK), 0);
  lv_label_set_text(s_title, "");
  lv_obj_align(s_title, LV_ALIGN_TOP_MID, -20, 12);
  lv_obj_remove_flag(s_title, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(s_title, LV_OBJ_FLAG_HIDDEN);
  s_close = draw::obj(screen, 320 - CLOSE_SZ - 2, 2, CLOSE_SZ, CLOSE_SZ, closeDraw);
  lv_obj_add_flag(s_close, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(s_close, onClose, LV_EVENT_PRESSED, nullptr);
  draw::show(s_close, false);
}

void show(bool on) {
  draw::show(s_close, on);
  if (!on) draw::show(s_title, false);
}

bool visible() { return s_close && !lv_obj_has_flag(s_close, LV_OBJ_FLAG_HIDDEN); }

void setTitle(const char* text) {
  if (!text || !*text) { draw::show(s_title, false); return; }
  lv_label_set_text(s_title, text);
  lv_obj_align(s_title, LV_ALIGN_TOP_MID, -20, 12);
  draw::show(s_title, true);
}

void raise() { if (s_close) lv_obj_move_foreground(s_close); }

}  // namespace gameshell
