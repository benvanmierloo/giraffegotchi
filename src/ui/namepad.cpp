#include "ui/namepad.h"

#include <string.h>

#include "core/life.h"
#include "core/text.h"
#include "render/draw.h"
#include "ui/theme.h"

namespace namepad {

namespace {

constexpr int SCR_W = 320, SCR_H = 240;

// Belgian AZERTY: the familiar school keyboard layout. A letter key is the capital; nameAppend
// normalises the case ("first upper, rest lower").
const char* const LETTERS[] = {"A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
                               "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", "\n",
                               "W", "X", "C", "V", "B", "N", ""};
// E-acute E-grave E-circumflex E-diaeresis A-grave / C-cedilla I-diaeresis O-diaeresis U-diaeresis.
const char* const ACCENTS[] = {"\xC3\x89", "\xC3\x88", "\xC3\x8A", "\xC3\x8B", "\xC3\x80", "\n",
                               "\xC3\x87", "\xC3\x8F", "\xC3\x96", "\xC3\x9C", ""};

DoneCb s_done = nullptr;
lv_obj_t* s_root = nullptr;
lv_obj_t* s_name = nullptr;      // the name label inside the pill
lv_obj_t* s_matrix = nullptr;
lv_obj_t* s_toggleLbl = nullptr;
char s_buf[life::NAME_BYTES] = {0};
bool s_accents = false;

uint16_t c565(uint32_t hex) { return lv_color_to_u16(theme::col(hex)); }

void refreshName() {
  char t[life::NAME_BYTES + 2];
  strcpy(t, s_buf);
  if (life::nameLetters(s_buf) < life::NAME_MAX_LETTERS) strcat(t, "_");   // the cursor, until the name is full
  lv_label_set_text(s_name, t);
}

void applyMap() {
  lv_buttonmatrix_set_map(s_matrix, s_accents ? ACCENTS : LETTERS);
  lv_buttonmatrix_set_button_ctrl_all(s_matrix, LV_BUTTONMATRIX_CTRL_NO_REPEAT);   // a held letter types once
  lv_label_set_text(s_toggleLbl, s_accents ? tr(TextId::NameAbc) : "\xC3\x89");
  lv_obj_center(s_toggleLbl);
}

void onKey(lv_event_t* e) {
  lv_obj_t* m = static_cast<lv_obj_t*>(lv_event_get_target(e));
  const uint32_t id = lv_buttonmatrix_get_selected_button(m);
  if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
  const char* key = lv_buttonmatrix_get_button_text(m, id);
  if (!life::nameAppend(s_buf, key)) return;     // a full name refuses the 9th letter
  refreshName();
  if (s_accents) { s_accents = false; applyMap(); }   // one accent, then back to the letters
}

void onToggle(lv_event_t*) { showAccents(!s_accents); }

void onBack(lv_event_t*) {
  life::nameBackspace(s_buf);
  refreshName();
}

void onOk(lv_event_t*) {
  if (!life::nameLetters(s_buf)) return;         // an empty name does nothing
  if (s_done) s_done(s_buf);
}

// The delete key's glyph (Fredoka has no arrow): a left-pointing tag with an x in it.
void backDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  lv_area_t a;
  lv_obj_get_coords(static_cast<lv_obj_t*>(lv_event_get_target(e)), &a);
  const int cx = (a.x1 + a.x2) / 2, cy = (a.y1 + a.y2) / 2;
  const uint16_t w = 0xFFFF, ink = c565(theme::PINK_DEEP);
  draw::fillTriangle(dc, cx - 15, cy, cx - 6, cy - 9, cx - 6, cy + 9, w);
  draw::fillRect(dc, cx - 6, cy - 9, 21, 19, w);
  draw::line(dc, cx - 2, cy - 4, cx + 6, cy + 4, ink);
  draw::line(dc, cx - 1, cy - 4, cx + 7, cy + 4, ink);
  draw::line(dc, cx + 6, cy - 4, cx - 2, cy + 4, ink);
  draw::line(dc, cx + 7, cy - 4, cx - 1, cy + 4, ink);
}

lv_obj_t* barButton(lv_obj_t* parent, int x, int w, lv_style_t* style, uint32_t pressedHex, lv_event_cb_t cb) {
  lv_obj_t* b = draw::obj(parent, x, 196, w, 40);
  lv_obj_add_style(b, style, 0);
  lv_obj_set_style_bg_color(b, theme::col(pressedHex), LV_STATE_PRESSED);
  lv_obj_set_flag(b, LV_OBJ_FLAG_CLICKABLE, true);
  lv_obj_add_event_cb(b, cb, LV_EVENT_PRESSED, nullptr);
  return b;
}

}  // namespace

void open(const char* prefill, DoneCb done) {
  if (s_root) return;
  s_done = done;
  life::nameFrom(s_buf, prefill);
  s_accents = false;

  s_root = draw::obj(lv_layer_top(), 0, 0, SCR_W, SCR_H);
  lv_obj_set_flag(s_root, LV_OBJ_FLAG_CLICKABLE, true);   // absorbs taps: nothing reaches the care buttons
  lv_obj_add_style(s_root, &theme::pickerPanel, 0);

  lv_obj_t* title = lv_label_create(s_root);
  lv_obj_set_style_text_font(title, theme::font20(), 0);
  lv_label_set_text(title, tr(TextId::NameTitle));
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 3);

  lv_obj_t* pill = draw::obj(s_root, 70, 30, 180, 34);
  lv_obj_add_style(pill, &theme::pickerTile, 0);
  s_name = lv_label_create(pill);
  lv_obj_set_style_text_font(s_name, theme::font20(), 0);
  lv_obj_center(s_name);

  s_matrix = lv_buttonmatrix_create(s_root);
  lv_obj_remove_style_all(s_matrix);
  lv_obj_set_pos(s_matrix, 4, 68);
  lv_obj_set_size(s_matrix, SCR_W - 8, 124);
  lv_obj_set_style_pad_row(s_matrix, 4, 0);
  lv_obj_set_style_pad_column(s_matrix, 4, 0);
  lv_obj_add_style(s_matrix, &theme::keypadKey, LV_PART_ITEMS);
  lv_obj_add_style(s_matrix, &theme::keypadKeyPressed, LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_add_event_cb(s_matrix, onKey, LV_EVENT_VALUE_CHANGED, nullptr);

  // Bottom bar: accents / delete / OK, real buttons so each can have its own colour.
  lv_obj_t* tog = barButton(s_root, 6, 96, &theme::pickerButton, theme::PINK_SHADOW, onToggle);
  s_toggleLbl = lv_label_create(tog);
  lv_obj_set_style_text_font(s_toggleLbl, theme::font20(), 0);
  lv_obj_t* del = barButton(s_root, 108, 96, &theme::pickerButton, theme::PINK_SHADOW, onBack);
  lv_obj_add_event_cb(del, onBack, LV_EVENT_LONG_PRESSED_REPEAT, nullptr);   // hold = keep deleting
  lv_obj_t* glyph = draw::obj(del, 0, 0, 96, 40, backDraw);
  lv_obj_set_flag(glyph, LV_OBJ_FLAG_CLICKABLE, false);
  lv_obj_t* ok = barButton(s_root, 210, 104, &theme::keypadOk, 0x145c3d, onOk);
  lv_obj_t* okl = lv_label_create(ok);
  lv_label_set_text(okl, tr(TextId::NameOk));
  lv_obj_center(okl);

  applyMap();
  refreshName();
}

void close() {
  if (s_root) lv_obj_delete_async(s_root);
  s_root = s_name = s_matrix = s_toggleLbl = nullptr;
  s_done = nullptr;
}

bool isOpen() { return s_root != nullptr; }

void showAccents(bool on) {
  if (!s_root) return;
  s_accents = on;
  applyMap();
}

const char* text() { return s_buf; }

}  // namespace namepad
