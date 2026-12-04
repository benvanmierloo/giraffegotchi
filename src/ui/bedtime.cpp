#include "bedtime.h"
#include "../play/tuning.h"
#include "../render/draw.h"

namespace bedtime {
namespace {

constexpr int REST_W = 70, REST_H = 44;          // the folded blanket waiting beside the pet
constexpr int LAMP_W = 30, LAMP_H = 52;
constexpr int GROUND_Y = 192;                    // the lamp stands on the ground line of the scene

constexpr uint16_t rgb565(uint32_t hex) {
  return (uint16_t)((((hex >> 16) & 0xF8) << 8) | (((hex >> 8) & 0xFC) << 3) | ((hex & 0xFF) >> 3));
}
constexpr uint16_t C_QUILT   = rgb565(0x9fd3f2);   // a sky-blue quilt
constexpr uint16_t C_QUILT2  = rgb565(0xc4e6fa);
constexpr uint16_t C_STITCH  = rgb565(0xffffff);
constexpr uint16_t C_EDGE    = rgb565(0xf08ab8);   // pink binding
constexpr uint16_t C_LAMP    = rgb565(0xffd23f);
constexpr uint16_t C_LAMP_HI = rgb565(0xfff2b0);
constexpr uint16_t C_STEM    = rgb565(0x8a5a3c);
constexpr uint16_t C_BASE    = rgb565(0x5a3d00);
constexpr uint16_t C_GLOW    = rgb565(0xfff7d6);

lv_obj_t* s_blanket = nullptr;
lv_obj_t* s_lamp = nullptr;
LampFn    s_onLamp = nullptr;
bool      s_open = false;
bool      s_sleep = false;                      // drawn over the sleeping pet
bool      s_laid = false;
Rect      s_pet = {0, 0, 0, 0};
int       s_lx = 0, s_ly = 0, s_lw = 0, s_lh = 0;      // the laid geometry
int       s_rx = 0, s_ry = 0;                          // the folded rest position
bool      s_pressing = false, s_dragged = false;
int       s_px0 = 0, s_py0 = 0;
bool      s_sliding = false;
uint32_t  s_slideT0 = 0;
int       s_fx = 0, s_fy = 0, s_fw = 0, s_fh = 0;      // slide start

void blanketDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const int x = a.x1, y = a.y1, w = a.x2 - a.x1 + 1, h = a.y2 - a.y1 + 1;
  if (!draw::visible(dc, x, y, w, h)) return;
  draw::fillEllipse(dc, x + w / 2, y + h / 2, w / 2, h / 2, C_EDGE);                       // pink binding
  draw::fillEllipse(dc, x + w / 2, y + h / 2, w / 2 - 3, h / 2 - 3, C_QUILT);              // the quilt
  // Quilted stitch lines across the face (the helpers cull each one against the clip).
  const int cols = 5, rows = 3;
  for (int i = 1; i < cols; i++) {
    const int lx = x + w * i / cols;
    draw::line(dc, lx, y + 4, lx, y + h - 5, C_STITCH);
  }
  for (int j = 1; j < rows; j++) {
    const int ly = y + h * j / rows;
    draw::line(dc, x + 4, ly, x + w - 5, ly, C_STITCH);
  }
  for (int j = 0; j < rows; j++)                                                           // a pillowy dot in each quilt cell
    for (int i = 0; i < cols; i++)
      draw::fillCircle(dc, x + w * (2 * i + 1) / (2 * cols), y + h * (2 * j + 1) / (2 * rows), 2, C_QUILT2);
}

void lampDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const int x = a.x1, y = a.y1;
  if (!draw::visible(dc, x, y, LAMP_W, LAMP_H)) return;
  const int cx = x + LAMP_W / 2;
  draw::fillCircle(dc, cx, y + 11, 11, C_GLOW);                                            // the soft glow
  draw::fillTriangle(dc, cx - 11, y + 20, cx + 11, y + 20, cx, y + 2, C_LAMP);             // the shade
  draw::fillTriangle(dc, cx - 5, y + 20, cx + 3, y + 20, cx - 2, y + 8, C_LAMP_HI);
  draw::fillRect(dc, cx - 1, y + 20, 3, LAMP_H - 26, C_STEM);                              // the stem
  draw::fillEllipse(dc, cx, y + LAMP_H - 4, 11, 4, C_BASE);                                // the base
}

void place(int x, int y, int w, int h) {
  lv_obj_invalidate(s_blanket);                         // the old area too (it moves / shrinks)
  lv_obj_set_pos(s_blanket, x, y);
  lv_obj_set_size(s_blanket, w, h);
  lv_obj_invalidate(s_blanket);
}

void computeGeometry(const Rect& pet) {
  s_pet = pet;
  s_lw = pet.w > 240 ? 240 : pet.w;                    // the body: the lower 55% of the sprite box
  s_lh = pet.h * 55 / 100;
  s_lx = pet.x + (pet.w - s_lw) / 2;
  s_ly = pet.y + pet.h - s_lh;
  s_rx = 6;                                            // folded on the ground, lower left
  s_ry = GROUND_Y - REST_H - 2;
}

void onBlanket(lv_event_t* e) {
  if (!s_open || s_laid) return;
  const lv_event_code_t c = lv_event_get_code(e);
  lv_point_t p = {0, 0};
  lv_indev_t* in = lv_indev_active();
  if (in) lv_indev_get_point(in, &p);
  if (c == LV_EVENT_PRESSED) {
    s_pressing = true; s_dragged = false; s_sliding = false;
    s_px0 = p.x; s_py0 = p.y;
  } else if (c == LV_EVENT_PRESSING && s_pressing) {
    const int dx = p.x - s_px0, dy = p.y - s_py0;
    if (!s_dragged && (dx * dx + dy * dy) > play_tune::BED_DRAG_PX * play_tune::BED_DRAG_PX) s_dragged = true;
    if (s_dragged) place(p.x - REST_W / 2, p.y - REST_H / 2, REST_W, REST_H);   // follows the finger
  } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
    if (!s_pressing) return;
    s_pressing = false;
    const bool onPet = !s_dragged || (c == LV_EVENT_RELEASED && s_pet.contains(p.x, p.y));
    if (onPet) {                                        // a tap, or a drop on the pet: slide it on
      s_fx = lv_obj_get_x(s_blanket); s_fy = lv_obj_get_y(s_blanket);
      s_fw = REST_W; s_fh = REST_H;
      s_sliding = true;
      s_slideT0 = 0;                                    // stamped by the first tick()
    } else {
      place(s_rx, s_ry, REST_W, REST_H);                // dropped elsewhere: back to its spot
    }
  }
}

void onLampEvent(lv_event_t*) {
  if (!s_open) return;
  s_sliding = false;
  s_laid = true;                                        // lamp first: the blanket lays itself on
  place(s_lx, s_ly, s_lw, s_lh);
  lv_obj_remove_flag(s_blanket, LV_OBJ_FLAG_CLICKABLE);
  if (s_onLamp) s_onLamp();
}

}  // namespace

void build(lv_obj_t* screen, LampFn onLamp) {
  s_onLamp = onLamp;
  s_lamp = draw::obj(screen, 0, 0, LAMP_W, LAMP_H, lampDraw);
  lv_obj_add_flag(s_lamp, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(s_lamp, 10);                // a child's finger: a bigger target than the drawing
  lv_obj_add_event_cb(s_lamp, onLampEvent, LV_EVENT_PRESSED, nullptr);
  draw::show(s_lamp, false);
  s_blanket = draw::obj(screen, 0, 0, REST_W, REST_H, blanketDraw);
  lv_obj_add_flag(s_blanket, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(s_blanket, onBlanket, LV_EVENT_ALL, nullptr);
  draw::show(s_blanket, false);
}

void open(uint32_t, const Rect& petBox) {
  computeGeometry(petBox);
  s_open = true; s_laid = false; s_sleep = false; s_pressing = false; s_sliding = false;
  lv_obj_add_flag(s_blanket, LV_OBJ_FLAG_CLICKABLE);
  place(s_rx, s_ry, REST_W, REST_H);
  lv_obj_set_pos(s_lamp, 320 - LAMP_W - 8, GROUND_Y - LAMP_H + 2);
  draw::show(s_blanket, true);
  draw::show(s_lamp, true);
}

void close() {
  s_open = false; s_laid = false; s_sleep = false; s_pressing = false; s_sliding = false;
  draw::show(s_blanket, false);
  draw::show(s_lamp, false);
}

bool isOpen() { return s_open; }
bool laid() { return s_laid; }
bool sleepingShown() { return s_sleep; }

void showSleeping(bool on, const Rect& petBox) {
  if (s_open) return;                                   // bedtime itself drives the blanket
  if (!on) {
    if (s_sleep) { s_sleep = false; s_laid = false; draw::show(s_blanket, false); }
    return;
  }
  const bool moved = s_pet.x != petBox.x || s_pet.y != petBox.y || s_pet.w != petBox.w || s_pet.h != petBox.h;
  if (s_sleep && !moved) return;
  computeGeometry(petBox);
  s_sleep = true; s_laid = true;
  lv_obj_remove_flag(s_blanket, LV_OBJ_FLAG_CLICKABLE);
  draw::show(s_lamp, false);
  place(s_lx, s_ly, s_lw, s_lh);
  draw::show(s_blanket, true);
}

void tick(uint32_t now) {
  if (!s_open || !s_sliding) return;
  if (!s_slideT0) s_slideT0 = now ? now : 1;
  const uint32_t t = now - s_slideT0;
  if (t >= play_tune::BED_LAY_MS) {
    s_sliding = false;
    s_laid = true;
    lv_obj_remove_flag(s_blanket, LV_OBJ_FLAG_CLICKABLE);
    place(s_lx, s_ly, s_lw, s_lh);
    return;
  }
  const int k = (int)(t * 256 / play_tune::BED_LAY_MS);                 // ease-out: 1 - (1-k)^2
  const int e = 256 - ((256 - k) * (256 - k)) / 256;
  place(s_fx + (s_lx - s_fx) * e / 256, s_fy + (s_ly - s_fy) * e / 256,
        s_fw + (s_lw - s_fw) * e / 256, s_fh + (s_lh - s_fh) * e / 256);
}

void debugShow(const Rect& petBox, bool lay) {
  open(0, petBox);
  if (lay) {
    s_laid = true;
    lv_obj_remove_flag(s_blanket, LV_OBJ_FLAG_CLICKABLE);
    place(s_lx, s_ly, s_lw, s_lh);
  }
}

}  // namespace bedtime
