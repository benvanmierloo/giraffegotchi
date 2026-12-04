#include "playmenu.h"
#include "theme.h"
#include "icons.h"
#include "../core/text.h"
#include "../render/draw.h"

namespace playmenu {
namespace {

constexpr int TILE = 92, GAP = 10;      // three tiles: 3*92 + 2*10 = 296 wide (>= 64 px each)
lv_obj_t* s_panel = nullptr;
ChoiceFn  s_cb = nullptr;

void onTile(lv_event_t* e) {
  if (s_cb) s_cb((Choice)(intptr_t)lv_event_get_user_data(e));
}

lv_obj_t* tile(lv_obj_t* row, const lv_image_dsc_t* icon, uint32_t bg, TextId text, Choice c) {
  lv_obj_t* t = draw::obj(row, 0, 0, TILE, TILE);
  lv_obj_add_style(t, &theme::pickerTile, 0);
  lv_obj_set_style_bg_color(t, theme::col(bg), 0);
  lv_obj_set_style_border_width(t, 2, 0);
  lv_obj_set_style_border_color(t, theme::rim(bg), 0);
  lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(t, onTile, LV_EVENT_PRESSED, (void*)(intptr_t)c);
  lv_obj_t* img = lv_image_create(t);
  lv_image_set_src(img, icon);
  lv_image_set_scale(img, 512);                         // the 20 px picture icons at 2x: 40 px
  lv_obj_align(img, LV_ALIGN_TOP_MID, 0, 14);
  lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* l = lv_label_create(t);
  lv_label_set_text(l, tr(text));
  lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, -8);
  return t;
}

}  // namespace

void open(ChoiceFn cb) {
  if (s_panel) return;
  s_cb = cb;
  s_panel = draw::obj(lv_layer_top(), 0, 0, 320, 240);
  lv_obj_add_flag(s_panel, LV_OBJ_FLAG_CLICKABLE);      // absorbs taps: nothing reaches the care buttons
  lv_obj_add_style(s_panel, &theme::pickerPanel, 0);
  lv_obj_t* body = draw::obj(s_panel, 0, 0, 320, 240);
  lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(body, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(body, 16, 0);

  lv_obj_t* row = draw::obj(body, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, GAP, 0);
  tile(row, &icon_treat, theme::MINT, TextId::PlayCatch, Choice::Catch);
  tile(row, &icon_book, theme::SKY_CANDY, TextId::PlayMemory, Choice::Memory);
  tile(row, &icon_ball, theme::PLAY_PINK, TextId::PlayQuick, Choice::Quick);

  lv_obj_t* back = draw::obj(body, 0, 0, 120, 44);      // the close control: >= 44 px tall
  lv_obj_add_style(back, &theme::pickerButton, 0);
  lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(back, onTile, LV_EVENT_PRESSED, (void*)(intptr_t)Choice::Close);
  lv_obj_t* bl = lv_label_create(back);
  lv_label_set_text(bl, tr(TextId::PickBack));
  lv_obj_center(bl);
}

void close() {
  if (s_panel) lv_obj_delete_async(s_panel);
  s_panel = nullptr;
}

bool isOpen() { return s_panel != nullptr; }

}  // namespace playmenu
