#include "ui/hud.h"

#include <string.h>

#include "core/hearts.h"
#include "ui/icons.h"
#include "ui/theme.h"

namespace hud {

namespace {

constexpr int SCR_W = 320;
constexpr int BAR_Y = -12;          // top corners sit off-screen; 26 px (y 0..25) show
constexpr int BAR_H = 38;
constexpr int CY = HEIGHT / 2;      // visible centre line (screen y)
constexpr int LOCAL = -BAR_Y;       // screen y -> bar-local y

// Right cluster: 4 meters x (10 px icon + 1 + 4 hearts of 8 px with 1 px gaps) + 3 x 6 px.
constexpr int METER_W = 10 + 1 + 4 * 8 + 3;                 // 46
constexpr int METER_GAP = 6;
constexpr int RIGHT_W = 4 * METER_W + 3 * METER_GAP;        // 202
constexpr int PAD = 6;
constexpr int RIGHT_X = SCR_W - PAD - RIGHT_W;              // 112
constexpr int LEFT_X = PAD;
constexpr int LEFT_W = RIGHT_X - PAD - LEFT_X;              // 100
constexpr int GAP = 4;
constexpr int NAME_MIN = 36;

constexpr uint32_t HOP_STEP_MS = 300;                       // one hop: up 150 ms, down 150 ms
constexpr uint32_t HOP_PERIOD_MS = 3 * HOP_STEP_MS + 3000;  // three hops, then a 3 s pause

lv_obj_t* s_bar = nullptr;
lv_obj_t* s_name = nullptr;
lv_obj_t* s_age = nullptr;
lv_obj_t* s_badge = nullptr;
lv_obj_t* s_badgeLbl = nullptr;
lv_obj_t* s_icon[4];
lv_obj_t* s_heart[4][4];

int8_t s_hearts[4] = {-1, -1, -1, -1};
bool s_low[4] = {false, false, false, false};
uint32_t s_lowSince[4];
int8_t s_hop[4] = {0, 0, 0, 0};
uint32_t s_now = 0;

const lv_image_dsc_t* const NEED_ICON[4] = {&icon_need_hunger_10, &icon_need_thirst_10,
                                            &icon_need_fun_10, &icon_need_clean_10};

int textW(const char* s, const lv_font_t* f) {
  if (!s || !*s) return 0;
  lv_point_t sz;
  lv_text_get_size(&sz, s, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  return sz.x;
}

lv_obj_t* label(lv_obj_t* parent, const lv_font_t* f) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_add_style(l, &theme::topBarText, 0);
  lv_obj_set_style_text_font(l, f, 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
  lv_label_set_text(l, "");   // a new label says "Text"
  lv_obj_set_flag(l, LV_OBJ_FLAG_CLICKABLE, false);
  return l;
}

// Name, age and badge share the left cluster. The name takes whatever the age
// and badge leave (so it shrinks first); the others keep their natural width.
void relayout() {
  if (!s_bar) return;
  const char* name = lv_label_get_text(s_name);
  const char* age = lv_label_get_text(s_age);
  const char* badge = lv_label_get_text(s_badgeLbl);
  const int nameFull = textW(name, theme::font14());
  const int ageFull = textW(age, theme::font12());
  const int badgeFull = textW(badge, theme::font12());
  // The name keeps at least a few letters (it shrinks first, down to NAME_MIN);
  // then the badge, then the age take what is left, clipped with "..." if need be.
  // Nothing ever reaches the fixed meters.
  const int nameMin = nameFull < NAME_MIN ? nameFull : NAME_MIN;
  int room = LEFT_W - nameMin;
  int badgeW = 0, ageW = 0;
  if (badgeFull && room > GAP + 12) { badgeW = badgeFull + 12; if (badgeW > room - GAP) badgeW = room - GAP; room -= GAP + badgeW; }
  if (ageFull && room > GAP + 6) { ageW = ageFull; if (ageW > room - GAP) ageW = room - GAP; room -= GAP + ageW; }
  int nameW = nameFull;
  if (nameW > nameMin + room) nameW = nameMin + room;

  const int nh = lv_font_get_line_height(theme::font14());
  const int ah = lv_font_get_line_height(theme::font12());
  lv_obj_set_size(s_name, nameW, nh);
  lv_obj_set_pos(s_name, LEFT_X, LOCAL + CY - nh / 2);
  int x = LEFT_X + nameW;
  if (badgeW) {   // the badge sits right after the name, then the age
    lv_obj_set_size(s_badge, badgeW, 16);
    lv_obj_set_pos(s_badge, x + GAP, LOCAL + CY - 8);
    lv_obj_set_width(s_badgeLbl, badgeW - 12);
    lv_obj_center(s_badgeLbl);
    x += GAP + badgeW;
  }
  if (ageW) {
    lv_obj_set_size(s_age, ageW + 1, ah);
    lv_obj_set_pos(s_age, x + GAP, LOCAL + CY - ah / 2 + 1);
  }
}

void setText(lv_obj_t* l, const char* t) {
  const char* now = lv_label_get_text(l);
  if (!t) t = "";
  if (strcmp(now, t) != 0) lv_label_set_text(l, t);
}

}  // namespace

void build(lv_obj_t* screen) {
  s_bar = lv_obj_create(screen);
  lv_obj_remove_style_all(s_bar);   // drops local pos/size too: set after
  lv_obj_add_style(s_bar, &theme::topBar, 0);
  lv_obj_set_pos(s_bar, 0, BAR_Y);
  lv_obj_set_size(s_bar, SCR_W, BAR_H);
  lv_obj_set_scrollable(s_bar, false);
  lv_obj_set_flag(s_bar, LV_OBJ_FLAG_CLICKABLE, false);   // taps fall through to the scene

  s_name = label(s_bar, theme::font14());
  s_age = label(s_bar, theme::font12());
  s_badge = lv_obj_create(s_bar);
  lv_obj_remove_style_all(s_badge);
  lv_obj_set_style_bg_opa(s_badge, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_badge, theme::col(theme::SUN), 0);
  lv_obj_set_style_radius(s_badge, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_scrollable(s_badge, false);
  lv_obj_set_flag(s_badge, LV_OBJ_FLAG_CLICKABLE, false);
  s_badgeLbl = lv_label_create(s_badge);
  lv_obj_set_style_text_font(s_badgeLbl, theme::font12(), 0);
  lv_obj_set_style_text_color(s_badgeLbl, theme::col(theme::SUN_INK), 0);
  lv_label_set_long_mode(s_badgeLbl, LV_LABEL_LONG_MODE_DOTS);
  lv_label_set_text(s_badgeLbl, "");
  lv_obj_add_flag(s_age, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(s_badge, LV_OBJ_FLAG_HIDDEN);

  for (int i = 0; i < 4; i++) {
    const int gx = RIGHT_X + i * (METER_W + METER_GAP);
    s_icon[i] = lv_image_create(s_bar);
    lv_image_set_src(s_icon[i], NEED_ICON[i]);
    lv_obj_set_pos(s_icon[i], gx, LOCAL + CY - 5);
    for (int k = 0; k < 4; k++) {
      s_heart[i][k] = lv_image_create(s_bar);
      lv_image_set_src(s_heart[i][k], &icon_heart_empty);
      lv_obj_set_pos(s_heart[i][k], gx + 11 + k * 9, LOCAL + CY - 4);
    }
  }
  relayout();
}

void setName(const char* name) { if (s_bar) { setText(s_name, name); relayout(); } }

void setAge(const char* age) {
  if (!s_bar) return;
  setText(s_age, age);
  const bool on = age && *age;
  if (on) lv_obj_remove_flag(s_age, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s_age, LV_OBJ_FLAG_HIDDEN);
  relayout();
}

void setVisible(bool visible) {
  if (!s_bar) return;
  if (visible) lv_obj_remove_flag(s_bar, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
}

void setBadge(const char* badge) {
  if (!s_bar) return;
  setText(s_badgeLbl, badge);
  const bool on = badge && *badge;
  if (on) lv_obj_remove_flag(s_badge, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s_badge, LV_OBJ_FLAG_HIDDEN);
  relayout();
}

void setNeeds(const uint8_t v[4], uint8_t lowThreshold) {
  if (!s_bar) return;
  for (int i = 0; i < 4; i++) {
    const int8_t n = (int8_t)heartsFor(v[i]);
    if (n != s_hearts[i]) {
      for (int k = 0; k < 4; k++) {
        const bool was = s_hearts[i] >= 0 && k < s_hearts[i];
        const bool is = k < n;
        if (s_hearts[i] < 0 || was != is) lv_image_set_src(s_heart[i][k], is ? &icon_heart_full : &icon_heart_empty);
      }
      s_hearts[i] = n;
    }
    const bool low = v[i] < lowThreshold;
    if (low && !s_low[i]) s_lowSince[i] = s_now;   // the hop starts from the first frame it is low
    if (!low && s_low[i] && s_hop[i] != 0) { s_hop[i] = 0; lv_obj_set_style_translate_y(s_icon[i], 0, 0); }
    s_low[i] = low;
  }
}

void tick(uint32_t now) {
  s_now = now;
  if (!s_bar) return;
  for (int i = 0; i < 4; i++) {
    int8_t y = 0;
    if (s_low[i]) {
      const uint32_t ph = (now - s_lowSince[i]) % HOP_PERIOD_MS;
      if (ph < 3 * HOP_STEP_MS) {
        const uint32_t k = ph % HOP_STEP_MS;                  // 0..299: up, then down
        const int up = (int)(k < HOP_STEP_MS / 2 ? k : HOP_STEP_MS - k);   // 0..150
        y = (int8_t)-((up * 2 + HOP_STEP_MS / 4) / (HOP_STEP_MS / 2));     // 0, -1, -2, -1, 0
      }
    }
    if (y != s_hop[i]) { s_hop[i] = y; lv_obj_set_style_translate_y(s_icon[i], y, 0); }
  }
}

}  // namespace hud
