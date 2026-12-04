#pragma once
#include <lvgl.h>
#include "ui/rect.h"

// List-driven round action bar (openspec candy-redesign D5). One to six actions,
// spread evenly across the bottom in list order; each is a 36 px candy circle
// with a picture icon, inside a transparent hit container that tiles the row
// (y 196..240) so off-circle taps and the flaky bottom panel edge still land.
// Hardware-free (LVGL only): the desktop simulator builds this file too.
//
// Adding an action = one ActionDef in main.cpp's ACTIONS[] + an icon in img/ui/
// (then `bun run icons`).

struct ActionDef {
  uint8_t id;                    // passed back to onPress as the event user_data
  const lv_image_dsc_t* icon;    // 20 px picture (ui/icons.h)
  uint32_t bgHex;                // candy background; the rim is derived from it
};

namespace actionbar {

constexpr int MAX_ACTIONS = 6;
constexpr int TOP = 196;       // hit containers start here (every pose box ends at y 194)
constexpr int CIRCLE = 36;
constexpr int CIRCLE_CY = 218; // circle centre, 4 px above the bottom edge

// Build the bar on `screen` (after the scene, so it draws over it). n > 6 logs
// "[actionbar] too many actions" and builds six. onPress fires on LV_EVENT_PRESSED
// (the press edge) with user_data = the ActionDef id.
void build(lv_obj_t* screen, const ActionDef* defs, int n, lv_event_cb_t onPress);

void setIcon(uint8_t id, const lv_image_dsc_t* icon);   // e.g. the context slot; position and hit area stay
void setLatched(uint8_t id, bool latched);              // white ring while a mode (bath, bedtime) is on
void setVisible(bool visible);                          // the egg screen replaces the controls (hatch-and-grow D6)
Rect hitRect(uint8_t id);                              // {0,0,0,0} for an unknown id
int count();                                            // buttons actually built

}  // namespace actionbar
