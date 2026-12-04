#include "ui/theme.h"

namespace theme {

lv_style_t topBar, topBarText, btnCircle, btnPressed, btnLatched,
           bubble, banner, statePill, pickerPanel, pickerTile, pickerButton, keypadKey, keypadKeyPressed, keypadOk;

static bool s_night = false;
static bool s_inited = false;

// The night-variant styles: day = cream + ink, night = navy + light text.
static void applyVariant() {
  lv_style_set_bg_color(&topBar, col(s_night ? NAVY : CREAM));
  lv_style_set_text_color(&topBarText, col(s_night ? NIGHT_TEXT : INK));
}

void init() {
  if (s_inited) return;
  s_inited = true;

  lv_style_init(&topBar);
  lv_style_set_bg_opa(&topBar, LV_OPA_80);   // over the sky; blends only inside the 26 px strip
  lv_style_set_radius(&topBar, 12);
  lv_style_set_border_width(&topBar, 0);
  lv_style_set_pad_all(&topBar, 0);   // hud places its children absolutely (6 px margins in hud.cpp)

  lv_style_init(&topBarText);
  lv_style_set_text_font(&topBarText, font14());
  applyVariant();

  // Action button: bg + rim colour are set per button (ActionDef.bgHex); the
  // shared style owns the shape. 3 px bottom-only rim = the mock's candy bubble.
  lv_style_init(&btnCircle);
  lv_style_set_radius(&btnCircle, LV_RADIUS_CIRCLE);
  lv_style_set_bg_opa(&btnCircle, LV_OPA_COVER);
  lv_style_set_border_width(&btnCircle, 3);
  lv_style_set_border_side(&btnCircle, LV_BORDER_SIDE_BOTTOM);
  lv_style_set_border_opa(&btnCircle, LV_OPA_COVER);

  lv_style_init(&btnPressed);
  lv_style_set_translate_y(&btnPressed, 2);
  lv_style_set_border_width(&btnPressed, 1);

  lv_style_init(&btnLatched);
  lv_style_set_outline_width(&btnLatched, 3);
  lv_style_set_outline_pad(&btnLatched, 1);
  lv_style_set_outline_color(&btnLatched, col(WHITE));
  lv_style_set_outline_opa(&btnLatched, LV_OPA_COVER);

  lv_style_init(&bubble);
  lv_style_set_bg_opa(&bubble, LV_OPA_COVER);
  lv_style_set_bg_color(&bubble, col(WHITE));
  lv_style_set_radius(&bubble, 12);
  lv_style_set_pad_hor(&bubble, 8);
  lv_style_set_pad_ver(&bubble, 4);
  lv_style_set_text_color(&bubble, col(INK));
  lv_style_set_text_font(&bubble, font14());

  lv_style_init(&banner);
  lv_style_set_bg_opa(&banner, LV_OPA_COVER);
  lv_style_set_bg_color(&banner, col(PINK_DEEP));
  lv_style_set_radius(&banner, 16);
  lv_style_set_border_width(&banner, 3);
  lv_style_set_border_side(&banner, LV_BORDER_SIDE_BOTTOM);
  lv_style_set_border_color(&banner, col(PINK_SHADOW));
  lv_style_set_pad_hor(&banner, 14);
  lv_style_set_pad_ver(&banner, 6);
  lv_style_set_text_color(&banner, col(WHITE));
  lv_style_set_text_font(&banner, font20());

  lv_style_init(&statePill);
  lv_style_set_bg_opa(&statePill, LV_OPA_COVER);
  lv_style_set_bg_color(&statePill, col(CREAM));
  lv_style_set_radius(&statePill, LV_RADIUS_CIRCLE);
  lv_style_set_pad_hor(&statePill, 14);
  lv_style_set_pad_ver(&statePill, 5);
  lv_style_set_text_color(&statePill, col(INK));
  lv_style_set_text_font(&statePill, font14());
  lv_style_set_text_align(&statePill, LV_TEXT_ALIGN_CENTER);

  lv_style_init(&pickerPanel);
  lv_style_set_bg_opa(&pickerPanel, LV_OPA_COVER);
  lv_style_set_bg_color(&pickerPanel, col(CREAM));
  lv_style_set_text_color(&pickerPanel, col(INK));
  lv_style_set_text_font(&pickerPanel, font14());

  lv_style_init(&pickerTile);
  lv_style_set_bg_opa(&pickerTile, LV_OPA_COVER);
  lv_style_set_bg_color(&pickerTile, col(PINK));
  lv_style_set_radius(&pickerTile, 10);
  lv_style_set_text_color(&pickerTile, col(INK));

  lv_style_init(&pickerButton);
  lv_style_set_bg_opa(&pickerButton, LV_OPA_COVER);
  lv_style_set_bg_color(&pickerButton, col(PINK_DEEP));
  lv_style_set_radius(&pickerButton, 14);
  lv_style_set_text_color(&pickerButton, col(WHITE));

  lv_style_init(&keypadKey);
  lv_style_set_bg_opa(&keypadKey, LV_OPA_COVER);
  lv_style_set_bg_color(&keypadKey, col(PINK));
  lv_style_set_radius(&keypadKey, 9);
  lv_style_set_border_width(&keypadKey, 0);
  lv_style_set_shadow_width(&keypadKey, 0);
  lv_style_set_text_color(&keypadKey, col(INK));
  lv_style_set_text_font(&keypadKey, font20());

  lv_style_init(&keypadKeyPressed);
  lv_style_set_bg_color(&keypadKeyPressed, col(PINK_DEEP));
  lv_style_set_text_color(&keypadKeyPressed, col(WHITE));

  lv_style_init(&keypadOk);
  lv_style_set_bg_opa(&keypadOk, LV_OPA_COVER);
  lv_style_set_bg_color(&keypadOk, col(MINT_DEEP));
  lv_style_set_radius(&keypadOk, 14);
  lv_style_set_text_color(&keypadOk, col(WHITE));
  lv_style_set_text_font(&keypadOk, font20());
}

void setNight(bool night) {
  if (night == s_night) return;   // no restyle (and no redraw) unless the variant flips
  s_night = night;
  if (!s_inited) return;
  applyVariant();
  lv_obj_report_style_change(&topBar);
  lv_obj_report_style_change(&topBarText);
}

bool isNight() { return s_night; }

}  // namespace theme
