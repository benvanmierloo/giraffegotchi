#pragma once
#include <lvgl.h>

// Candy theme (openspec candy-redesign D1): the ONE place that owns control
// colours, shared styles and fonts. Hardware-free (LVGL only), so the desktop
// simulator builds it too. Styles are created once in theme::init(); an object
// uses one with lv_obj_add_style(obj, &theme::xxx, 0). Nothing else hard-codes
// control colours.

LV_FONT_DECLARE(fredoka_12);
LV_FONT_DECLARE(fredoka_14);
LV_FONT_DECLARE(fredoka_20);

namespace theme {

// Palette (hex RGB). Day/night variants of the top bar live in the styles below.
constexpr uint32_t PINK        = 0xffb3d9;   // light candy surfaces, picker tiles
constexpr uint32_t PINK_DEEP   = 0xe2408c;   // banner, accents
constexpr uint32_t PINK_SHADOW = 0xa8205e;   // banner rim
constexpr uint32_t HEART       = 0xff4f9a;   // filled hearts
constexpr uint32_t MINT        = 0xc9f5d6;   // FEED button, tiles
constexpr uint32_t MINT_DEEP   = 0x1b7a51;   // rims on mint
constexpr uint32_t SKY_CANDY   = 0xcdeeff;   // DRINK button
constexpr uint32_t LAVENDER    = 0xe9dcff;   // CLEAN button
constexpr uint32_t PLAY_PINK   = 0xffd0e7;   // PLAY button
constexpr uint32_t PEACH       = 0xffdcb8;   // context button (house / medicine / moon / treat)
constexpr uint32_t SUN         = 0xffd23f;   // BOOK button, badge
constexpr uint32_t SUN_INK     = 0x5a3d00;   // badge text
constexpr uint32_t CREAM       = 0xfff8fc;   // top bar (day), picker panel, state pill
constexpr uint32_t WHITE       = 0xffffff;   // bubble
constexpr uint32_t INK         = 0x2e1729;   // text
constexpr uint32_t NAVY        = 0x141d45;   // night top bar
constexpr uint32_t NAVY_ACCENT = 0x2f4a86;   // night accents
constexpr uint32_t NIGHT_TEXT  = 0xfbe9f4;   // text on navy

inline lv_color_t col(uint32_t hex) { return lv_color_hex(hex); }
inline lv_color_t rim(uint32_t hex) { return lv_color_darken(lv_color_hex(hex), LV_OPA_20); }   // button rim

// Fonts (three sizes only).
inline const lv_font_t* font12() { return &fredoka_12; }   // age line, badge, small labels
inline const lv_font_t* font14() { return &fredoka_14; }   // name, bubble text, picker names (default)
inline const lv_font_t* font20() { return &fredoka_20; }   // banner

// Shared styles (valid after init()).
extern lv_style_t topBar;        // cream/navy surface, rounded bottom corners (set up by hud, group 3)
extern lv_style_t topBarText;    // ink / night-text label colour + fredoka_14
extern lv_style_t btnCircle;     // round 36 px bubble: bottom-only rim, no bg colour (per action)
extern lv_style_t btnPressed;    // sink 2 px + 1 px rim (the bg darkens per button)
extern lv_style_t btnLatched;    // white ring (LV_STATE_CHECKED)
extern lv_style_t bubble;        // white speech bubble
extern lv_style_t banner;        // pinkDeep pill with a pinkShadow rim, white text
extern lv_style_t statePill;     // cream pill, ink text: "see you after school!"
extern lv_style_t pickerPanel;   // cream panel
extern lv_style_t pickerTile;    // pink tile, ink text
extern lv_style_t pickerButton;  // pink back/more button
extern lv_style_t keypadKey;     // naming keypad letter key (LV_PART_ITEMS): pink, ink text, font20
extern lv_style_t keypadKeyPressed;   // ... pressed: pinkDeep, white text
extern lv_style_t keypadOk;      // the OK button: mint-deep, white text

void init();                     // once, before any control is built (setup())
void setNight(bool night);       // recolour the night-variant styles (top bar) and restyle users
bool isNight();

}  // namespace theme
