#include "pethit.h"
#include "../render/draw.h"

namespace pethit {
namespace {
lv_obj_t* s_obj = nullptr;
EdgeFn    s_cb = nullptr;

void onEvent(lv_event_t* e) {
  if (!s_cb) return;
  const lv_event_code_t c = lv_event_get_code(e);
  Edge edge;
  if (c == LV_EVENT_PRESSED) edge = PRESS;
  else if (c == LV_EVENT_PRESSING) edge = PRESSING;
  else if (c == LV_EVENT_RELEASED) edge = RELEASE;
  else return;
  lv_point_t p = {0, 0};
  lv_indev_t* in = lv_indev_active();
  if (in) lv_indev_get_point(in, &p);
  s_cb(edge, p.x, p.y);
}
}  // namespace

void build(lv_obj_t* parent, EdgeFn cb) {
  s_cb = cb;
  s_obj = lv_obj_create(parent);
  lv_obj_remove_style_all(s_obj);                       // transparent, no border, no padding
  lv_obj_add_flag(s_obj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(s_obj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(s_obj, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);
  lv_obj_remove_flag(s_obj, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
  lv_obj_set_size(s_obj, 10, 10);
  lv_obj_add_event_cb(s_obj, onEvent, LV_EVENT_ALL, nullptr);
  draw::show(s_obj, false);
}

void setBox(int x, int y, int w, int h) {
  if (!s_obj) return;
  lv_obj_set_pos(s_obj, x, y);
  lv_obj_set_size(s_obj, w, h);
}

void enable(bool on) { if (s_obj) draw::show(s_obj, on); }

}  // namespace pethit
