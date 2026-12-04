#include "ui.h"
#include "ui/theme.h"
#include "ui/decor.h"
#include <math.h>
#if __has_include("src/core/lv_obj_event_private.h")
#include "src/core/lv_obj_event_private.h"   // lv_cover_check_info_t: the sky claims its area
#define SKY_COVERS 1
#endif

// RGB565 colours (the TFT_eSPI names these used to have).
static const uint16_t C_WHITE = 0xFFFF, C_RED = 0xF800, C_GREEN = 0x07E0, C_CYAN = 0x07FF;
static const uint16_t C_YELLOW = 0xFFE0, C_MAGENTA = 0xF81F, C_DARKGREY = 0x7BEF;
static const uint16_t C_DARKGREEN = 0x03E0, C_NAVY = 0x000F, C_SILVER = 0xC618;

static const int SCR_W = 320, SCR_H = 240;
static const int SUN_R = 16;     // sun/moon radius (universal, not biome-specific)
static const int MAX_FF = 12;    // firefly pool size (positions come from the biome)
static const int MAX_BLADES = 32;

uint16_t SKY_COLOR    = 0x6DBC;
uint16_t GROUND_COLOR = 0xCD4B;
static SkyPhase s_phaseId = PHASE_DAY;
static uint32_t s_phase = 0;     // breeze phase (ms)

// The active biome supplies all scene props (palette, grass, trees, stars,
// fireflies) — AD-15. Read on every draw, so a swap needs no object churn.
static const Biome* biome() { return activeSpecies().biome; }

// ---------------------------------------------------------------- objects
static lv_obj_t* s_root;
static lv_obj_t* s_sky;            // sky/ground + stars
static lv_obj_t* s_cel;            // sun / moon
static lv_obj_t* s_trees;          // biome tree hook
static lv_obj_t* s_cloud[2];
static lv_obj_t* s_bird[3];
static lv_obj_t* s_ff[MAX_FF];
static lv_obj_t* s_flutter;        // wandering daytime butterfly
static lv_obj_t* s_poop[Pet::MAX_POOP];
static lv_obj_t* s_grass;          // grass blades (sway)

// Mover state the draw callbacks read.
static int  s_celX = 288, s_celY = 52;  static bool s_celSun = true;
static bool s_celDrawnSun = true;
static bool s_birdUp[3] = {false, false, false};
static bool s_flutterFlap = false;
static int8_t s_bladeDx[MAX_BLADES];

static const int CLOUD_Y[2] = {50, 72};
static const int BIRD_Y[3]  = {58, 86, 66};
static const int POOP_X[Pet::MAX_POOP] = {48, 48, 264, 264};
static const int POOP_Y[Pet::MAX_POOP] = {162, 186, 162, 186};

// Object boxes: (x, y) is the art's anchor, the box is what the object covers.
static void celBox(int cx, int cy, int& x, int& y) { x = cx - SUN_R - 1; y = cy - SUN_R - 4; }  // 40x37 (incl. crescent bite)
static const int CEL_W = 2 * SUN_R + 8, CEL_H = 2 * SUN_R + 5;
static const int CLOUD_W = 44, CLOUD_H = 16;     // anchor at (+4, +3)
static const int BIRD_W = 10, BIRD_H = 8;        // anchor at (+1, +3)
static const int FF_W = 5;                       // anchor at centre (+2, +2)
static const int FLUT_W = 31, FLUT_H = 20;       // anchor at (+15, +9)
static const int POOP_W = 26, POOP_H = 22;       // anchor at (+13, +15)

static lv_area_t coords(lv_event_t* e) {
  lv_area_t a;
  lv_obj_get_coords(static_cast<lv_obj_t*>(lv_event_get_target(e)), &a);
  return a;
}

// ---------------------------------------------------------------- art
void drawAcaciaTree(DrawCtx& dc, int bx, int by) {
  if (!draw::visible(dc, bx - 25, by - 62, 50, 62)) return;
  draw::fillRect(dc, bx - 2, by - 42, 4, 42, 0x6A40);             // trunk
  draw::line(dc, bx, by - 40, bx - 9, by - 48, 0x6A40);           // branches
  draw::line(dc, bx, by - 40, bx + 9, by - 48, 0x6A40);
  draw::fillRect(dc, bx - 22, by - 54, 44, 9, 0x33A0);            // flat-top canopy
  draw::fillRect(dc, bx - 17, by - 58, 34, 6, 0x3BC0);
  draw::fillRect(dc, bx - 10, by - 61, 20, 4, 0x4440);
}

static void drawCelestialAt(DrawCtx& dc, int cx, int cy, bool sun) {
  if (sun) {
    draw::fillCircle(dc, cx, cy, SUN_R, 0xFEC0);              // warm yellow
    draw::fillCircle(dc, cx - 4, cy - 4, SUN_R / 2, 0xFF30);  // highlight
  } else {
    draw::fillCircle(dc, cx, cy, SUN_R, 0xE73C);              // pale moon
    draw::fillCircle(dc, cx + 6, cy - 3, SUN_R, SKY_COLOR);   // crescent bite (only ever over sky/stars)
  }
}

static void drawCloud(DrawCtx& dc, int x, int y) {
  const int dx[4] = {7, 18, 28, 17}, dy[4] = {4, 3, 4, 7};
  const int rx[4] = {8, 10, 7, 20},  ry[4] = {4, 5, 4, 2};
  for (int k = 0; k < 4; k++) draw::fillEllipse(dc, x + dx[k], y + dy[k], rx[k], ry[k], 0xF79E);
}

static void drawBird(DrawCtx& dc, int x, int y, bool up) {
  const uint16_t c = 0x4208;
  if (up) { draw::line(dc, x, y + 2, x + 3, y - 1, c); draw::line(dc, x + 3, y - 1, x + 6, y + 2, c); }
  else    { draw::line(dc, x, y,     x + 3, y + 2, c); draw::line(dc, x + 3, y + 2, x + 6, y,     c); }
}

static void drawPoop(DrawCtx& dc, int x, int y) {
  draw::fillEllipse(dc, x,     y,     11, 5, 0x6B40);   // base coil (brown)
  draw::fillEllipse(dc, x - 1, y - 6,  8, 4, 0x7BC0);
  draw::fillEllipse(dc, x,     y - 11, 5, 3, 0x9CC0);
}

void drawApple(DrawCtx& dc, int x, int y, int r) {
  if (r <= 0) return;
  draw::fillCircle(dc, x, y, r, C_RED);
  draw::fillCircle(dc, x - r / 3, y - r / 3, r / 4 + 1, 0xFBCC);                 // shine
  draw::fillRect(dc, x, y - r - 3, 1, 4, 0x6300);                                // stem
  draw::fillTriangle(dc, x + 1, y - r - 2, x + 7, y - r - 5, x + 4, y - r + 1, C_GREEN);  // leaf
}

void drawDrink(DrawCtx& dc, int cx, int cy, int fillPct) {
  const int w = 18, h = 24;
  const int x = cx - w / 2, y = cy - h / 2;
  const int wh = (h - 4) * fillPct / 100;                                       // water height
  if (wh > 0) draw::fillRect(dc, x + 2, y + h - 2 - wh, w - 4, wh, 0x047F);     // water (blue)
  if (wh > 2) draw::fillRect(dc, x + 2, y + h - 2 - wh, w - 4, 1, C_CYAN);      // surface
  draw::fillRect(dc, x, y, w, 1, C_WHITE);         draw::fillRect(dc, x, y + h - 1, w, 1, C_WHITE);   // glass
  draw::fillRect(dc, x, y, 1, h, C_WHITE);         draw::fillRect(dc, x + w - 1, y, 1, h, C_WHITE);
  draw::fillRect(dc, x + 1, y, 1, h, C_SILVER);    draw::fillRect(dc, x + w - 2, y, 1, h, C_SILVER);
}

void drawSparkle(DrawCtx& dc, int x, int y, int s, uint16_t color) {
  if (s <= 0) return;
  draw::fillRect(dc, x, y - s, 1, 2 * s + 1, color);
  draw::fillRect(dc, x - s, y, 2 * s + 1, 1, color);
  const int d = s / 2;                                  // shorter diagonals
  if (d > 0) { draw::line(dc, x - d, y - d, x + d, y + d, color); draw::line(dc, x - d, y + d, x + d, y - d, color); }
}

void drawButterfly(DrawCtx& dc, int x, int y, bool flapOpen) {
  const uint16_t wing = 0xFC60, edge = 0x6180;
  const int wf = flapOpen ? 7 : 3, wh = flapOpen ? 4 : 6;
  draw::fillEllipse(dc, x - wf, y - 1, wf, wh, wing);              // upper wings
  draw::fillEllipse(dc, x + wf, y - 1, wf, wh, wing);
  draw::fillEllipse(dc, x - wf + 1, y + 3, wf - 1, wh - 1, wing);  // lower wings
  draw::fillEllipse(dc, x + wf - 1, y + 3, wf - 1, wh - 1, wing);
  draw::fillRect(dc, x, y - 5, 1, 11, edge);                       // body
  draw::pixel(dc, x - 1, y - 6, edge);                             // antennae
  draw::pixel(dc, x + 1, y - 6, edge);
}

void drawBubble(DrawCtx& dc, int x, int y, int r) {
  draw::circle(dc, x, y, r, 0xCE79);                    // pale blue-white ring
  draw::pixel(dc, x - r / 2, y - r / 2, C_WHITE);       // highlight
}

void drawKite(DrawCtx& dc, int x, int y, int tailPhase) {
  draw::fillTriangle(dc, x, y - 5, x - 5, y, x + 5, y, 0xF800);    // red upper sail
  draw::fillTriangle(dc, x - 5, y, x + 5, y, x, y + 7, 0xFFE0);    // yellow lower sail
  draw::line(dc, x, y - 5, x, y + 7, 0x4208);                      // spine
  draw::line(dc, x - 5, y, x + 5, y, 0x4208);                      // spar
  const int tx = x + ((tailPhase & 1) ? 2 : -2);                   // single tail bow
  draw::fillTriangle(dc, x - 2, y + 7, x + 2, y + 7, tx, y + 10, 0xFB40);
}

void drawZ(DrawCtx& dc, int x, int y, int s, uint16_t c) {
  const int w = 5 * s, h = 7 * s;
  draw::fillRect(dc, x, y, w, s, c);                   // top bar
  draw::fillRect(dc, x, y + h - s, w, s, c);           // bottom bar
  for (int k = 0; k < s; k++) draw::line(dc, x + w - 1 - k, y + s, x + s - 1 - k, y + h - s - 1, c);   // diagonal
}

// ---------------------------------------------------------------- layer callbacks
static void skyDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  const int hz = horizonY();
  draw::fillRect(dc, 0, 0, SCR_W, hz, SKY_COLOR);
  draw::fillRect(dc, 0, hz, SCR_W, SCR_H - hz, GROUND_COLOR);
  const Biome* bio = biome();
  if (s_phaseId == PHASE_NIGHT && bio)
    for (int i = 0; i < bio->starN; i++) draw::pixel(dc, bio->stars[i].x, bio->stars[i].y, 0xFFFF);
}

// The sky + ground rects paint every pixel of the screen, so the sky tells LVGL it
// covers any area: each refresh area then starts drawing at the sky instead of at the
// (transparent) screen and scene root, saving their draw calls once per area.
// (lv_event_set_cover_res only strengthens a result, and the base class has already
// said NOT_COVER because the sky has no background style, hence the direct write.)
static void skyCover(lv_event_t* e) {
#ifdef SKY_COVERS
  lv_cover_check_info_t* info = static_cast<lv_cover_check_info_t*>(lv_event_get_param(e));
  lv_area_t c;
  lv_obj_get_coords(static_cast<lv_obj_t*>(lv_event_get_current_target(e)), &c);
  if (info->res != LV_COVER_RES_MASKED && info->area->x1 >= c.x1 && info->area->x2 <= c.x2 &&
      info->area->y1 >= c.y1 && info->area->y2 <= c.y2)
    info->res = LV_COVER_RES_COVER;
#else
  (void)e;
#endif
}

static void treesDraw(lv_event_t* e) {
  const Biome* bio = biome();
  if (!bio || !bio->treeDraw) return;
  DrawCtx dc = draw::ctx(e);
  for (int i = 0; i < bio->treeN; i++) {
    const TreePos& t = bio->trees[i];
    if (draw::visible(dc, t.x - 25, t.baseY - 62, 50, 62)) bio->treeDraw(dc, t.x, t.baseY);
  }
}

static void bladeBox(const Blade& b, lv_area_t& a) {
  a.x1 = b.x - (b.amp + 3); a.x2 = b.x + b.amp + 2;
  a.y1 = b.y - b.h - 1;     a.y2 = b.y;
}
static int bladeDxLive(const Blade& b) { return (int)(b.amp * sinf((s_phase + b.x * 9) / 360.0f)); }

static void grassDraw(lv_event_t* e) {
  const Biome* bio = biome();
  if (!bio) return;
  DrawCtx dc = draw::ctx(e);
  for (int i = 0; i < bio->grassN; i++) {
    const Blade& b = bio->grass[i];
    lv_area_t a; bladeBox(b, a);
    if (!draw::visible(dc, a.x1, a.y1, a.x2 - a.x1 + 1, a.y2 - a.y1 + 1)) continue;
    const int dx = i < MAX_BLADES ? s_bladeDx[i] : bladeDxLive(b);
    draw::line(dc, b.x, b.y, b.x - 2 + dx, b.y - b.h + 2, b.c);
    draw::line(dc, b.x, b.y, b.x + dx,     b.y - b.h,     b.c);
    draw::line(dc, b.x, b.y, b.x + 2 + dx, b.y - b.h + 2, b.c);
  }
}

static void celDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e);
  drawCelestialAt(dc, a.x1 + SUN_R + 1, a.y1 + SUN_R + 4, s_celDrawnSun);
}
static void cloudDraw(lv_event_t* e) { DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e); drawCloud(dc, a.x1 + 4, a.y1 + 3); }
static void birdDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e);
  const int i = (int)(intptr_t)lv_event_get_user_data(e);
  drawBird(dc, a.x1 + 1, a.y1 + 3, s_birdUp[i]);
}
static void ffDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e);
  draw::fillCircle(dc, a.x1 + 2, a.y1 + 2, 1, 0xC7E0);
  draw::pixel(dc, a.x1 + 2, a.y1 + 2, 0xFFE0);
}
static void flutterDraw(lv_event_t* e) { DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e); drawButterfly(dc, a.x1 + 15, a.y1 + 9, s_flutterFlap); }
static void poopDraw(lv_event_t* e) { DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e); drawPoop(dc, a.x1 + 13, a.y1 + 15); }

// ---------------------------------------------------------------- scene API
namespace ui {

void buildScene(lv_obj_t* screen) {
  lv_obj_set_style_bg_opa(screen, LV_OPA_TRANSP, 0);   // the sky layer paints every pixel
  s_root  = draw::obj(screen, 0, 0, SCR_W, SCR_H);
  s_sky   = draw::obj(s_root, 0, 0, SCR_W, SCR_H, skyDraw);
  lv_obj_add_event_cb(s_sky, skyCover, LV_EVENT_COVER_CHECK, nullptr);
  int cx, cy; celBox(s_celX, s_celY, cx, cy);
  s_cel   = draw::obj(s_root, cx, cy, CEL_W, CEL_H, celDraw);
  s_trees = draw::obj(s_root, 0, 0, SCR_W, SCR_H, treesDraw);
  decor::build(s_root);   // seasons / birthday layer + props: behind the clouds, poop, grass and the pet
  for (int i = 0; i < 2; i++) { s_cloud[i] = draw::obj(s_root, -100, CLOUD_Y[i] - 3, CLOUD_W, CLOUD_H, cloudDraw); draw::show(s_cloud[i], false); }
  for (int i = 0; i < 3; i++) {
    s_bird[i] = draw::obj(s_root, -100, BIRD_Y[i] - 3, BIRD_W, BIRD_H);
    lv_obj_add_event_cb(s_bird[i], birdDraw, LV_EVENT_DRAW_MAIN, (void*)(intptr_t)i);
    draw::show(s_bird[i], false);
  }
  for (int i = 0; i < MAX_FF; i++) { s_ff[i] = draw::obj(s_root, 0, 0, FF_W, FF_W, ffDraw); draw::show(s_ff[i], false); }
  s_flutter = draw::obj(s_root, -100, 0, FLUT_W, FLUT_H, flutterDraw); draw::show(s_flutter, false);
  for (int i = 0; i < Pet::MAX_POOP; i++) {
    s_poop[i] = draw::obj(s_root, POOP_X[i] - 13, POOP_Y[i] - 15, POOP_W, POOP_H, poopDraw);
    draw::show(s_poop[i], false);
  }
  s_grass = draw::obj(s_root, 0, 0, SCR_W, SCR_H, grassDraw);
  onSpeciesChanged();
}

lv_obj_t* sceneRoot() { return s_root; }

void repaint() { if (s_root) lv_obj_invalidate(s_root); }

// Shrink a full-width layer to the rows it can draw in: LVGL runs an object's draw
// callback for every invalidated area it overlaps, so a full-screen grass / tree layer
// cost a callback per falling flake, bird and pet part (frame-time-regression).
static void fitBand(lv_obj_t* o, int y0, int y1) {
  if (y1 < y0) { y0 = 0; y1 = 0; }
  if (lv_obj_get_y(o) != y0 || lv_obj_get_height(o) != y1 - y0 + 1) {
    lv_obj_set_pos(o, 0, y0);
    lv_obj_set_size(o, SCR_W, y1 - y0 + 1);
  }
}

void onSpeciesChanged() {
  decor::setHorizon(horizonY());
  const Biome* bio = biome();
  int gy0 = SCR_H, gy1 = -1, ty0 = SCR_H, ty1 = -1;
  if (bio) {
    for (int i = 0; i < bio->grassN; i++) {           // bladeBox's rows
      const Blade& b = bio->grass[i];
      if (b.y - b.h - 1 < gy0) gy0 = b.y - b.h - 1;
      if (b.y > gy1) gy1 = b.y;
    }
    if (bio->treeDraw) for (int i = 0; i < bio->treeN; i++) {   // treesDraw's cull box
      const TreePos& t = bio->trees[i];
      if (t.baseY - 62 < ty0) ty0 = t.baseY - 62;
      if (t.baseY - 1 > ty1) ty1 = t.baseY - 1;
    }
  }
  fitBand(s_grass, gy0, gy1);
  fitBand(s_trees, ty0, ty1);
  for (int i = 0; i < MAX_BLADES; i++) s_bladeDx[i] = (bio && i < bio->grassN) ? (int8_t)bladeDxLive(bio->grass[i]) : 0;
  for (int i = 0; i < MAX_FF; i++) draw::show(s_ff[i], false);   // previous biome's fireflies; re-lit next tick
  repaint();
}

void setPhase(uint32_t now) { s_phase = now; }

static void moveTo(lv_obj_t* o, int x, int y) {
  if (lv_obj_get_x(o) != x || lv_obj_get_y(o) != y) lv_obj_set_pos(o, x, y);
}

static bool s_sceneryOn = true;

static void areaJoin(lv_area_t& r, const lv_area_t& a, const lv_area_t& b) {
  r.x1 = a.x1 < b.x1 ? a.x1 : b.x1; r.y1 = a.y1 < b.y1 ? a.y1 : b.y1;
  r.x2 = a.x2 > b.x2 ? a.x2 : b.x2; r.y2 = a.y2 > b.y2 ? a.y2 : b.y2;
}

// Game mode (play-and-games D5): the moving scenery (clouds, birds, critters, grass, trees) is hidden; the
// sky / ground and the sun or moon stay as the backdrop. Off = skipped in animateScenery().
void setScenery(bool on) {
  if (on == s_sceneryOn) return;
  s_sceneryOn = on;
  if (s_trees) draw::show(s_trees, on);
  if (s_grass) draw::show(s_grass, on);
  if (!on) {
    for (int i = 0; i < 2; i++) draw::show(s_cloud[i], false);
    for (int i = 0; i < 3; i++) draw::show(s_bird[i], false);
    for (int i = 0; i < MAX_FF; i++) draw::show(s_ff[i], false);
    draw::show(s_flutter, false);
  }
}

void animateScenery() {
  const Biome* bio = biome();
  if (!s_sceneryOn) {                    // only the sun / moon arc keeps moving
    int cx, cy; celBox(s_celX, s_celY, cx, cy);
    moveTo(s_cel, cx, cy);
    if (s_celSun != s_celDrawnSun) { s_celDrawnSun = s_celSun; lv_obj_invalidate(s_cel); }
    return;
  }

  // Grass: invalidate only the blades whose tip moved (absolute coords), merged into a
  // few clusters. Every invalidated area costs a whole scene pass, and LVGL only joins
  // areas that touch, so 16 swaying blades meant up to 16 passes a frame and (with the
  // seasonal particles) overflowed LVGL's 32-area buffer into full-screen redraws.
  // A blade joins a cluster when that adds fewer pixels than a pass costs.
  if (bio) {
    constexpr int MAX_CL = 4, MERGE_PX = 1200;
    lv_area_t cl[MAX_CL];
    int ncl = 0;
    for (int i = 0; i < bio->grassN && i < MAX_BLADES; i++) {
      const int dx = bladeDxLive(bio->grass[i]);
      if (dx == s_bladeDx[i]) continue;
      s_bladeDx[i] = (int8_t)dx;
      lv_area_t a; bladeBox(bio->grass[i], a);
      int best = -1, bestCost = 0;
      for (int k = 0; k < ncl; k++) {
        lv_area_t u;
        areaJoin(u, cl[k], a);
        const int cost = (int)lv_area_get_size(&u) - (int)lv_area_get_size(&cl[k]) - (int)lv_area_get_size(&a);
        if (best < 0 || cost < bestCost) { best = k; bestCost = cost; }
      }
      if (best >= 0 && (bestCost < MERGE_PX || ncl == MAX_CL)) { const lv_area_t c = cl[best]; areaJoin(cl[best], c, a); }
      else cl[ncl++] = a;
    }
    for (int k = 0; k < ncl; k++) lv_obj_invalidate_area(s_grass, &cl[k]);
  }

  // Clouds drift slowly; birds fly and flap.
  for (int i = 0; i < 2; i++) {
    moveTo(s_cloud[i], (int)((s_phase / 70 + i * 190) % 400) - 40 - 4, CLOUD_Y[i] - 3);
    draw::show(s_cloud[i], true);
  }
  for (int i = 0; i < 3; i++) {
    const bool up = ((s_phase / 160 + i) & 1);
    moveTo(s_bird[i], (int)((s_phase / 28 + i * 140) % 380) - 20 - 1, BIRD_Y[i] - 3);
    if (up != s_birdUp[i]) { s_birdUp[i] = up; lv_obj_invalidate(s_bird[i]); }
    draw::show(s_bird[i], true);
  }

  // Sun/moon arc (and the sun<->moon swap).
  int cx, cy; celBox(s_celX, s_celY, cx, cy);
  moveTo(s_cel, cx, cy);
  if (s_celSun != s_celDrawnSun) { s_celDrawnSun = s_celSun; lv_obj_invalidate(s_cel); }

  // Critters: fireflies blink at dusk/night; a butterfly wanders low by day,
  // ducking behind the pet (it's below the pet in z-order).
  const bool night = (s_phaseId == PHASE_DUSK || s_phaseId == PHASE_NIGHT);
  const bool day   = (s_phaseId >= PHASE_DAWN && s_phaseId <= PHASE_AFTERNOON);
  const int ffn = bio ? (bio->ffN < MAX_FF ? bio->ffN : MAX_FF) : 0;
  for (int i = 0; i < MAX_FF; i++) {
    const bool lit = i < ffn && night && (sinf((s_phase + i * 1700) / 420.0f) > 0.25f);
    if (lit) {
      const int nx = bio->fireflies[i].x + (int)(6.0f * sinf((s_phase + i * 900)  / 700.0f));
      const int ny = bio->fireflies[i].y + (int)(4.0f * sinf((s_phase + i * 1300) / 500.0f));
      moveTo(s_ff[i], nx - 2, ny - 2);
    }
    draw::show(s_ff[i], lit);
  }
  if (day) {
    const int  nx   = (int)((s_phase / 45) % 360) - 20;
    const int  ny   = 130 + (int)(8.0f * sinf(s_phase / 260.0f));
    const bool flap = (s_phase / 120) & 1;
    moveTo(s_flutter, nx - 15, ny - 9);
    if (flap != s_flutterFlap) { s_flutterFlap = flap; lv_obj_invalidate(s_flutter); }
  }
  draw::show(s_flutter, day);
}

void setPoops(uint8_t count) {
  for (int i = 0; i < Pet::MAX_POOP; i++) draw::show(s_poop[i], i < count);
}

}  // namespace ui

void setCelestial(int cx, int cy, bool isSun) { s_celX = cx; s_celY = cy; s_celSun = isSun; }

void setSkyPhase(SkyPhase p) {
  s_phaseId = p;
  const Biome* b = biome();   // palette table travels with the species (AD-15)
  if (b) { SKY_COLOR = b->palette[p].sky; GROUND_COLOR = b->palette[p].ground; }
  theme::setNight(p == PHASE_DUSK || p == PHASE_NIGHT);   // chrome flips in the same frame as the sky
  ui::repaint();
}

SkyPhase currentSkyPhase() { return s_phaseId; }

// ---------------------------------------------------------------- controls
namespace ui {

// Status line (kind-care-rules): a cream pill, centred in the scene band y 28..192
// (clear of the top bar and the action bar). The context button lives in the action bar.
static lv_obj_t* s_status = nullptr;
static TextId    s_statusId = TextId::Count;

void buildControls(lv_obj_t* screen) {
  s_status = lv_label_create(screen);
  lv_obj_remove_style_all(s_status);
  lv_obj_add_style(s_status, &theme::statePill, 0);
  lv_obj_set_style_max_width(s_status, 300, 0);
  lv_label_set_long_mode(s_status, LV_LABEL_LONG_WRAP);
  lv_obj_align(s_status, LV_ALIGN_TOP_MID, 0, 84);
  draw::show(s_status, false);
}

void setStatus(TextId id) {
  s_statusId = id;
  if (!s_status) return;
  if (id == TextId::Count) { draw::show(s_status, false); return; }
  lv_label_set_text(s_status, tr(id));
  draw::show(s_status, true);
}

void relabel() {
  setStatus(s_statusId);
}

}  // namespace ui
