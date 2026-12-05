#include "ui/decor.h"

#include <stdio.h>
#include <string.h>

#include "core/season.h"
#include "core/text.h"
#include "render/draw.h"
#include "ui/fx.h"
#include "ui/icons.h"

#ifdef ARDUINO
#include "io/settings.h"
#endif

namespace decor {

namespace {

constexpr int SCR_W = 320, SCR_H = 240;
constexpr int LINE_Y = 30;            // bunting / lights string: just under the 26 px top bar
constexpr int SWAG_W = 160, SAG = 10;
constexpr int STRIP_Y0 = LINE_Y - 2, STRIP_Y1 = LINE_Y + SAG + 16;   // everything the string draws
constexpr uint32_t TWINKLE_MS = 600;

// Props: fixed ground spots clear of the pet box, the poop slots (x 48 / 264) and
// the button row (y >= 192).
constexpr int CAKE_X = 4, CAKE_Y = 148;
constexpr int PUMPKIN_X = 282, PUMPKIN_Y = 168;

// Two thin layers, not one full-screen one: LVGL draws every object that overlaps an
// invalidated area, so a full-screen layer ran its callback for every grass blade,
// particle and pet part on every frame. Each layer only covers what it draws.
lv_obj_t* s_layer = nullptr;           // the bunting / lights string (y STRIP_Y0..STRIP_Y1)
lv_obj_t* s_drifts = nullptr;          // the snow drifts along the horizon
lv_obj_t* s_cake = nullptr;
lv_obj_t* s_pumpkin = nullptr;
int s_horizon = 165;
season::DateDecor s_now = {season::Ambient::None, season::Special::None, false};
bool s_known = false;
int s_month = 0, s_day = 0;
int s_greetedKey = 0;                  // month * 100 + day of the last greeting (RAM only: a restart re-greets once)
bool s_pending = false;
uint8_t s_phase = 0;
uint32_t s_nextTwinkle = 0;

bool s_bOverride = false;
int s_bMonth = 0, s_bDay = 0;
char s_bName[24] = "";

bool snow() { return s_known && s_now.ambient == season::Ambient::Snow; }
bool bunting() { return s_known && s_now.special == season::Special::Birthday; }
bool lights() { return s_known && s_now.special == season::Special::Lights; }

// y of the string at x: two sagging swags across the screen
int stringY(int x) {
  const int u = x % SWAG_W;                          // 0..159
  return LINE_Y + SAG * 4 * u * (SWAG_W - u) / (SWAG_W * SWAG_W);
}

const uint16_t FLAG[5] = {0xFA8F, 0xFEA0, 0x9FF2, 0xCE7F, 0x9EDF};       // pink yellow mint lavender sky
const uint16_t BULB[4] = {0xF9A6, 0xFEA0, 0x4FE9, 0x5DFF};               // red yellow green blue

void drawString(DrawCtx& dc, bool flags) {
  if (!draw::visible(dc, 0, STRIP_Y0, SCR_W, STRIP_Y1 - STRIP_Y0)) return;
  for (int x = 0; x < SCR_W; x += 8)                 // the string itself
    draw::line(dc, x, stringY(x), x + 8, stringY(x + 8), flags ? 0xFFFF : 0x2965);
  int i = 0;
  for (int x = 10; x < SCR_W; x += 20, i++) {
    const int y = stringY(x);
    if (flags) draw::fillTriangle(dc, x - 7, y, x + 7, y, x, y + 14, FLAG[i % 5]);
    else       draw::fillCircle(dc, x, y + 3, 3, BULB[(i + s_phase) % 4]);
  }
}

void layerDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  if (bunting()) drawString(dc, true);
  else if (lights()) drawString(dc, false);
}

// The drift band: the pills below reach from s_horizon - DRIFT_UP to s_horizon + DRIFT_DOWN.
constexpr int DRIFT_UP = 7, DRIFT_DOWN = 12;

void driftsDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  for (int x = 14, i = 0; x < SCR_W + 30; x += 46, i++) {    // behind the grass and the pet
    const int rx = 24 + (i * 7) % 11, ry = 6 + (i * 5) % 3;
    draw::fillEllipse(dc, x, s_horizon + 2, rx, ry, 0xFFFF);
    draw::fillEllipse(dc, x + 6, s_horizon + 5, rx - 8, ry - 2, 0xEF7D);   // soft shade underneath
  }
}

void applyProps() {
  draw::show(s_cake, bunting());
  draw::show(s_pumpkin, s_known && s_now.special == season::Special::Pumpkin);
  draw::show(s_layer, bunting() || lights());
  draw::show(s_drifts, snow());
}

void applyAmbient() {
  using season::Ambient;
  switch (s_known ? s_now.ambient : Ambient::None) {
    case Ambient::Snow:   fx::setAmbient(true, fx::Particle::Flake); break;
    case Ambient::Hearts: fx::setAmbient(true, fx::Particle::Heart, fx::Motion::Up); break;
    case Ambient::Petals: fx::setAmbient(true, fx::Particle::Petal); break;
    case Ambient::Leaves: fx::setAmbient(true, fx::Particle::Leaf); break;
    default:              fx::setAmbient(false); break;
  }
}

void fireGreeting() {
  char text[48];
  const bool bday = s_now.special == season::Special::Birthday;
  if (bday) {
    int m, d;
    const char* name = "";
    birthdayInfo(m, d, name);
    if (name && name[0]) snprintf(text, sizeof(text), tr(TextId::BdayNamed), name);
    else snprintf(text, sizeof(text), "%s", tr(TextId::Bday));
    fx::banner(text, fx::Burst::Hearts);
    fx::burst(fx::Particle::Star, SCR_W / 2, 110, 2, 120);       // hearts from the banner + a couple of stars
  } else {
    snprintf(text, sizeof(text), "%s", tr(TextId::NewYear));
    fx::banner(text, fx::Burst::Stars);
  }
  s_greetedKey = s_month * 100 + s_day;
  s_pending = false;
  printf("[decor] greeting: \"%s\"\n", text);
}

}  // namespace

void build(lv_obj_t* sceneRoot) {
  if (s_layer) return;
  s_layer = draw::obj(sceneRoot, 0, STRIP_Y0, SCR_W, STRIP_Y1 - STRIP_Y0 + 1, layerDraw);
  draw::show(s_layer, false);
  s_drifts = draw::obj(sceneRoot, 0, s_horizon - DRIFT_UP, SCR_W, DRIFT_UP + DRIFT_DOWN + 1, driftsDraw);
  draw::show(s_drifts, false);
  s_cake = lv_image_create(sceneRoot);
  lv_image_set_src(s_cake, &icon_cake);
  lv_obj_set_pos(s_cake, CAKE_X, CAKE_Y);
  lv_obj_set_flag(s_cake, LV_OBJ_FLAG_CLICKABLE, false);
  lv_obj_add_flag(s_cake, LV_OBJ_FLAG_HIDDEN);
  s_pumpkin = lv_image_create(sceneRoot);
  lv_image_set_src(s_pumpkin, &icon_pumpkin);
  lv_obj_set_pos(s_pumpkin, PUMPKIN_X, PUMPKIN_Y);
  lv_obj_set_flag(s_pumpkin, LV_OBJ_FLAG_CLICKABLE, false);
  lv_obj_add_flag(s_pumpkin, LV_OBJ_FLAG_HIDDEN);
}

void setHorizon(int y) {
  if (y == s_horizon) return;
  s_horizon = y;
  if (s_drifts) lv_obj_set_y(s_drifts, s_horizon - DRIFT_UP);   // invalidates the old and the new band
}

void setBirthday(int month, int day, const char* name) {
  s_bOverride = true;
  s_bMonth = month;
  s_bDay = day;
  snprintf(s_bName, sizeof(s_bName), "%s", name ? name : "");
}

bool birthdayInfo(int& month, int& day, const char*& name) {
  month = day = 0;
  name = "";
  if (s_bOverride) { month = s_bMonth; day = s_bDay; name = s_bName; return month >= 1 && month <= 12; }
#ifdef ARDUINO
  uint8_t m = 0, d = 0;
  if (!settings::birthday(m, d) || m == 0) return false;   // none stored (and no CARE_BIRTHDAY_* build flag): no birthday
  month = m; day = d;
  name = settings::childName();
  return true;
#else
  return false;
#endif
}

void setDate(int month, int day) {
  if (!s_layer) return;
  int bm = 0, bd = 0;
  const char* name;
  birthdayInfo(bm, bd, name);
  s_month = month;
  s_day = day;
  s_now = season::decorFor(month, day, bm, bd);
  s_known = month >= 1 && month <= 12;
  s_pending = s_known && s_now.greet && (month * 100 + day) != s_greetedKey;
  applyProps();
  applyAmbient();
  lv_obj_invalidate(s_layer);
  lv_obj_invalidate(s_drifts);
  printf("[decor] %d-%02d: ambient %d, special %d%s\n", month, day, (int)s_now.ambient, (int)s_now.special,
         s_pending ? ", greeting pending" : "");
}

void rearm() { s_greetedKey = 0; }

void tick(uint32_t now, bool canGreet) {
  if (!s_layer) return;
  if (s_pending && canGreet) fireGreeting();
  if (lights() && (int32_t)(now - s_nextTwinkle) >= 0) {   // twinkle: only the strip is invalidated
    s_nextTwinkle = now + TWINKLE_MS;
    s_phase = (uint8_t)((s_phase + 1) & 3);
    lv_area_t a = {0, STRIP_Y0, SCR_W - 1, STRIP_Y1};
    lv_obj_invalidate_area(s_layer, &a);
  }
}

}  // namespace decor
