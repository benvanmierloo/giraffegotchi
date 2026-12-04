#include "bath.h"
#include "theme.h"
#include "../core/play.h"
#include "../play/tuning.h"
#include "../render/draw.h"

namespace bath {
namespace {

constexpr int SPONGE_W = 34, SPONGE_H = 24;
constexpr int SPONGE_DY = 16;           // the sponge sits this far above the fingertip so the finger does not hide it
constexpr int BAR_X = 60, BAR_Y = 30, BAR_W = 200, BAR_H = 10;
constexpr int N_BUB = 4;
constexpr int BUB_SZ = 14;
constexpr uint32_t BUB_MS = 900;        // a bubble's rise
constexpr int BUB_RISE = 44;

constexpr uint16_t rgb565(uint32_t hex) {
  return (uint16_t)((((hex >> 16) & 0xF8) << 8) | (((hex >> 8) & 0xFC) << 3) | ((hex & 0xFF) >> 3));
}
constexpr uint16_t C_SPONGE = rgb565(theme::SUN);
constexpr uint16_t C_RIM    = rgb565(0xc99a00);
constexpr uint16_t C_HOLE   = rgb565(0xe0a800);
constexpr uint16_t C_FOAM   = rgb565(0xffffff);
constexpr uint16_t C_BUB    = rgb565(0xbfe9ff);
constexpr uint16_t C_BUB_HI = rgb565(0xffffff);

lv_obj_t* s_sponge = nullptr;
lv_obj_t* s_bar = nullptr;
lv_obj_t* s_bub[N_BUB] = {};
uint32_t  s_bubT0[N_BUB] = {};          // 0 = free
int16_t   s_bubX[N_BUB] = {}, s_bubY[N_BUB] = {};
bool      s_on = false;
Rect      s_pet = {0, 0, 0, 0};
play::TravelMeter s_meter;
bool      s_seg = false;                // a scrub segment is running (the finger is inside the pet box)
int       s_banked = 0;                 // counted px of finished segments
int       s_pct = 0;
int       s_bubbleAt = 0;               // next bubble at this total px
uint32_t  s_lastTouch = 0;
int       s_spX = 0, s_spY = 0;

lv_style_t s_barBg, s_barInd;
bool       s_styled = false;

void spongeDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const int x = a.x1, y = a.y1;
  if (!draw::visible(dc, x, y, SPONGE_W, SPONGE_H)) return;
  draw::fillRect(dc, x + 1, y + 1, SPONGE_W - 2, SPONGE_H - 2, C_RIM);          // rim
  draw::fillRect(dc, x + 2, y, SPONGE_W - 4, SPONGE_H - 2, C_SPONGE);            // body, rounded by the corner cuts
  draw::fillRect(dc, x, y + 2, SPONGE_W, SPONGE_H - 6, C_SPONGE);
  draw::fillCircle(dc, x + 8, y + 8, 2, C_HOLE);                                 // holes
  draw::fillCircle(dc, x + 20, y + 6, 3, C_HOLE);
  draw::fillCircle(dc, x + 26, y + 14, 2, C_HOLE);
  draw::fillCircle(dc, x + 12, y + 15, 2, C_HOLE);
  draw::fillRect(dc, x + 6, y + SPONGE_H - 4, SPONGE_W - 12, 2, C_FOAM);          // a soapy edge
}

void bubbleDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  if (!draw::visible(dc, a.x1, a.y1, BUB_SZ, BUB_SZ)) return;
  const int cx = a.x1 + BUB_SZ / 2, cy = a.y1 + BUB_SZ / 2;
  draw::fillCircle(dc, cx, cy, 5, C_BUB);
  draw::circle(dc, cx, cy, 5, C_BUB_HI);
  draw::pixel(dc, cx - 2, cy - 2, C_BUB_HI);
  draw::pixel(dc, cx - 1, cy - 2, C_BUB_HI);
}

void placeSponge(int fx, int fy) {
  s_spX = fx - SPONGE_W / 2;
  s_spY = fy - SPONGE_DY - SPONGE_H / 2;
  if (s_spY < 0) s_spY = 0;
  lv_obj_set_pos(s_sponge, s_spX, s_spY);
}

void spawnBubble(uint32_t now) {
  for (int i = 0; i < N_BUB; i++) {
    if (s_bubT0[i]) continue;
    s_bubT0[i] = now ? now : 1;
    s_bubX[i] = (int16_t)(s_spX + 4 + (int)((now / 7 + i * 13) % (SPONGE_W - 8)) - BUB_SZ / 2);
    s_bubY[i] = (int16_t)(s_spY - 2);
    lv_obj_set_pos(s_bub[i], s_bubX[i], s_bubY[i]);
    draw::show(s_bub[i], true);
    return;
  }   // all four rising: the pool skips rather than queues
}

void tickBubbles(uint32_t now) {
  for (int i = 0; i < N_BUB; i++) {
    if (!s_bubT0[i]) continue;
    const uint32_t t = now - s_bubT0[i];
    if (t >= BUB_MS) { s_bubT0[i] = 0; draw::show(s_bub[i], false); continue; }
    const int y = s_bubY[i] - (int)((uint32_t)BUB_RISE * t / BUB_MS);
    const int x = s_bubX[i] + (((t / 150) & 1) ? 2 : -2);   // a little wobble
    lv_obj_set_pos(s_bub[i], x, y);
  }
}

void setBar(int pct) {
  if (pct == s_pct) return;
  s_pct = pct;
  lv_bar_set_value(s_bar, pct, LV_ANIM_OFF);
}

}  // namespace

void build(lv_obj_t* screen) {
  if (!s_styled) {
    s_styled = true;
    lv_style_init(&s_barBg);
    lv_style_set_bg_opa(&s_barBg, LV_OPA_COVER);
    lv_style_set_bg_color(&s_barBg, theme::col(theme::CREAM));
    lv_style_set_radius(&s_barBg, BAR_H / 2);
    lv_style_set_border_width(&s_barBg, 2);
    lv_style_set_border_color(&s_barBg, theme::col(theme::PINK_SHADOW));
    lv_style_init(&s_barInd);
    lv_style_set_bg_opa(&s_barInd, LV_OPA_COVER);
    lv_style_set_bg_color(&s_barInd, theme::col(theme::PINK_DEEP));
    lv_style_set_radius(&s_barInd, BAR_H / 2);
  }
  s_bar = lv_bar_create(screen);
  lv_obj_remove_style_all(s_bar);
  lv_obj_add_style(s_bar, &s_barBg, LV_PART_MAIN);
  lv_obj_add_style(s_bar, &s_barInd, LV_PART_INDICATOR);
  lv_obj_remove_flag(s_bar, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_pos(s_bar, BAR_X, BAR_Y);
  lv_obj_set_size(s_bar, BAR_W, BAR_H);
  lv_bar_set_range(s_bar, 0, 100);
  lv_bar_set_value(s_bar, 0, LV_ANIM_OFF);
  draw::show(s_bar, false);
  for (int i = 0; i < N_BUB; i++) {
    s_bub[i] = draw::obj(screen, 0, 0, BUB_SZ, BUB_SZ, bubbleDraw);
    draw::show(s_bub[i], false);
  }
  s_sponge = draw::obj(screen, 0, 0, SPONGE_W, SPONGE_H, spongeDraw);
  draw::show(s_sponge, false);
}

void start(uint32_t now, const Rect& petBox) {
  s_pet = petBox;
  s_on = true;
  s_seg = false;
  s_banked = 0;
  s_pct = -1;
  s_bubbleAt = play_tune::BATH_BUBBLE_PX;
  s_lastTouch = now;
  for (int i = 0; i < N_BUB; i++) { s_bubT0[i] = 0; draw::show(s_bub[i], false); }
  setBar(0);
  draw::show(s_bar, true);
  placeSponge(160, 120);                // waits mid-scene until the first touch
  draw::show(s_sponge, true);
}

void stop() {
  s_on = false;
  s_seg = false;
  draw::show(s_sponge, false);
  draw::show(s_bar, false);
  for (int i = 0; i < N_BUB; i++) { s_bubT0[i] = 0; draw::show(s_bub[i], false); }
}

bool active() { return s_on; }
int percent() { return s_pct < 0 ? 0 : s_pct; }

Result tick(uint32_t now, bool down, int x, int y) {
  if (!s_on) return Result::None;
  tickBubbles(now);
  if (!down) {
    if (s_seg) { s_banked += s_meter.travel(); s_seg = false; }   // the finger lifted: bank the segment
    if (now - s_lastTouch >= play_tune::BATH_IDLE_MS) return Result::Idle;
    return Result::None;
  }
  s_lastTouch = now;
  placeSponge(x, y);                    // the sponge follows the finger anywhere
  if (s_pet.contains(x, y)) {
    if (!s_seg) { s_meter.begin(x, y, now); s_seg = true; }
    else s_meter.sample(x, y, now);     // beats are not used here: only the jitter-filtered travel
  } else if (s_seg) {                   // the finger left the pet: bank, so travel over empty scene adds nothing
    s_banked += s_meter.travel();
    s_seg = false;
  }
  const int total = s_banked + (s_seg ? s_meter.travel() : 0);
  const int pct = total >= play_tune::BATH_PX ? 100 : total * 100 / play_tune::BATH_PX;
  setBar(pct);
  while (total >= s_bubbleAt) { spawnBubble(now); s_bubbleAt += play_tune::BATH_BUBBLE_PX; }
  return pct >= 100 ? Result::Complete : Result::None;
}

void debugShow(int pct, int sx, int sy, uint32_t now) {
  s_on = true;
  setBar(pct < 0 ? 0 : pct > 100 ? 100 : pct);
  draw::show(s_bar, true);
  placeSponge(sx, sy);
  draw::show(s_sponge, true);
  spawnBubble(now);
  spawnBubble(now + 330);
  spawnBubble(now + 660);
  for (int i = 0; i < 3; i++)           // frozen mid-rise (the simulator does not tick the bath)
    lv_obj_set_pos(s_bub[i], s_spX + 2 + i * 12, s_spY - 14 - i * 13);
}

}  // namespace bath
