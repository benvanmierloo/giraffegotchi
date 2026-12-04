#include "ui/actionbar.h"

#include <stdio.h>

#include "ui/theme.h"

namespace actionbar {

namespace {

constexpr int SCREEN_W = 320;
constexpr int SCREEN_H = 240;

struct Slot {
  uint8_t id;
  Rect hit;
  lv_obj_t* circle;
  lv_obj_t* img;
};
Slot s_slot[MAX_ACTIONS];
int s_n = 0;

// The hit container is the clickable object; it forwards its pressed state to
// the circle so the visible bubble sinks and darkens while the finger is down.
void forwardPress(lv_event_t* e) {
  lv_obj_t* circle = static_cast<lv_obj_t*>(lv_event_get_user_data(e));
  switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSED:    lv_obj_add_state(circle, LV_STATE_PRESSED); break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST: lv_obj_remove_state(circle, LV_STATE_PRESSED); break;
    default: break;
  }
}

Slot* find(uint8_t id) {
  for (int i = 0; i < s_n; i++) if (s_slot[i].id == id) return &s_slot[i];
  return nullptr;
}

}  // namespace

void build(lv_obj_t* screen, const ActionDef* defs, int n, lv_event_cb_t onPress) {
  if (n > MAX_ACTIONS) {
    printf("[actionbar] too many actions (%d), showing %d\n", n, MAX_ACTIONS);
    n = MAX_ACTIONS;
  }
  s_n = n;
  const int hitH = SCREEN_H - TOP;
  for (int i = 0; i < n; i++) {
    const ActionDef& d = defs[i];
    const int x0 = i * SCREEN_W / n, x1 = (i + 1) * SCREEN_W / n;   // exact tiling: no overlap, no gap
    const int w = x1 - x0;

    lv_obj_t* hit = lv_obj_create(screen);
    lv_obj_remove_style_all(hit);   // drops local pos/size too (LVGL 9 stores them as styles): set after
    lv_obj_set_pos(hit, x0, TOP);
    lv_obj_set_size(hit, w, hitH);
    lv_obj_set_scrollable(hit, false);
    lv_obj_set_flag(hit, LV_OBJ_FLAG_CLICKABLE, true);

    lv_obj_t* c = lv_obj_create(hit);
    lv_obj_remove_style_all(c);
    lv_obj_add_style(c, &theme::btnCircle, 0);
    lv_obj_add_style(c, &theme::btnPressed, LV_STATE_PRESSED);
    lv_obj_add_style(c, &theme::btnLatched, LV_STATE_CHECKED);
    lv_obj_set_size(c, CIRCLE, CIRCLE);
    lv_obj_set_pos(c, (w - CIRCLE) / 2, CIRCLE_CY - CIRCLE / 2 - TOP);
    lv_obj_set_style_bg_color(c, theme::col(d.bgHex), 0);
    lv_obj_set_style_bg_color(c, lv_color_darken(theme::col(d.bgHex), LV_OPA_20), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(c, theme::rim(d.bgHex), 0);
    lv_obj_set_flag(c, LV_OBJ_FLAG_CLICKABLE, false);
    lv_obj_set_scrollable(c, false);

    lv_obj_t* img = lv_image_create(c);
    lv_image_set_src(img, d.icon);
    lv_obj_align(img, LV_ALIGN_CENTER, 0, -1);   // the 3 px rim sits below the icon's optical centre
    lv_obj_set_flag(img, LV_OBJ_FLAG_CLICKABLE, false);

    lv_obj_add_event_cb(hit, forwardPress, LV_EVENT_ALL, c);
    lv_obj_add_event_cb(hit, onPress, LV_EVENT_PRESSED, (void*)(intptr_t)d.id);

    s_slot[i] = {d.id, {(int16_t)x0, (int16_t)TOP, (int16_t)w, (int16_t)hitH}, c, img};
  }
}

void setIcon(uint8_t id, const lv_image_dsc_t* icon) {
  Slot* s = find(id);
  if (s && icon) lv_image_set_src(s->img, icon);
}

void setLatched(uint8_t id, bool latched) {
  Slot* s = find(id);
  if (!s) return;
  if (latched) lv_obj_add_state(s->circle, LV_STATE_CHECKED);
  else lv_obj_remove_state(s->circle, LV_STATE_CHECKED);
}

void setVisible(bool visible) {
  for (int i = 0; i < s_n; i++) {
    lv_obj_t* hit = lv_obj_get_parent(s_slot[i].circle);
    if (visible) lv_obj_remove_flag(hit, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(hit, LV_OBJ_FLAG_HIDDEN);
  }
}

Rect hitRect(uint8_t id) {
  const Slot* s = find(id);
  return s ? s->hit : Rect{0, 0, 0, 0};
}

int count() { return s_n; }

}  // namespace actionbar
