#include "ui.h"
#include "ui/theme.h"
#include <math.h>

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
  int cx, cy; celBox(s_celX, s_celY, cx, cy);
  s_cel   = draw::obj(s_root, cx, cy, CEL_W, CEL_H, celDraw);
  s_trees = draw::obj(s_root, 0, 0, SCR_W, SCR_H, treesDraw);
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

void onSpeciesChanged() {
  const Biome* bio = biome();
  for (int i = 0; i < MAX_BLADES; i++) s_bladeDx[i] = (bio && i < bio->grassN) ? (int8_t)bladeDxLive(bio->grass[i]) : 0;
  for (int i = 0; i < MAX_FF; i++) draw::show(s_ff[i], false);   // previous biome's fireflies; re-lit next tick
  repaint();
}

void setPhase(uint32_t now) { s_phase = now; }

static void moveTo(lv_obj_t* o, int x, int y) {
  if (lv_obj_get_x(o) != x || lv_obj_get_y(o) != y) lv_obj_set_pos(o, x, y);
}

void animateScenery() {
  const Biome* bio = biome();

  // Grass: invalidate only the blades whose tip moved (absolute coords; the grass
  // layer covers the screen at 0,0).
  if (bio) for (int i = 0; i < bio->grassN && i < MAX_BLADES; i++) {
    const int dx = bladeDxLive(bio->grass[i]);
    if (dx == s_bladeDx[i]) continue;
    s_bladeDx[i] = (int8_t)dx;
    lv_area_t a; bladeBox(bio->grass[i], a);
    lv_obj_invalidate_area(s_grass, &a);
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

const Rect BOOK_HIT = { 256, 182, 64, 58 };

static const Rect BTN_RECT[BTN_COUNT] = {
  {  4, 198, 60, 38}, { 68, 198, 60, 38}, {132, 198, 60, 38}, {196, 198, 60, 38}, {260, 198, 60, 38},
};
// Labels come from the NL/EN table (core/text.h); BOOK is art-only (Count = no label).
static const TextId   BTN_TEXT[BTN_COUNT] = {TextId::BtnFeed, TextId::BtnDrink, TextId::BtnPlay, TextId::BtnClean, TextId::Count};
static lv_obj_t* s_btnLbl[BTN_COUNT];
static const uint16_t BTN_BG[BTN_COUNT]    = {C_DARKGREEN, 0x019F, 0xC300, 0x6810, C_NAVY};
static lv_obj_t* s_btn[BTN_COUNT];

static const int      METER_X[4]     = {2, 80, 158, 236};
static const uint16_t METER_COLOR[4] = {C_GREEN, C_CYAN, C_YELLOW, C_MAGENTA};
static const TextId   METER_TEXT[4]  = {TextId::MeterHunger, TextId::MeterThirst, TextId::MeterFun, TextId::MeterClean};
static lv_obj_t* s_meterLbl[4];
static lv_obj_t* s_bar[4];
static int s_meterVal[4] = {-1, -1, -1, -1};

// Set a button label's text and keep every letter inside the button: a word too
// wide for Fredoka 14 (WASSEN is 63 px in a 60 px button) drops to 12.
static void setFittedLabel(lv_obj_t* l, const char* text, int maxW) {
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, &fredoka_14, 0);
  lv_obj_update_layout(l);
  if (lv_obj_get_width(l) > maxW) lv_obj_set_style_text_font(l, &fredoka_12, 0);
}
static const int BTN_TEXT_MAX_W = 54;   // 60 px button - 1 px border each side - 2 px air each side

// Placeholder context button + status line (kind-care-rules D10); candy-redesign restyles both.
static const Rect CTX_RECT = {244, 22, 72, 26};
static const int  CTX_TEXT_MAX_W = 66;
static lv_obj_t* s_ctxBtn = nullptr;
static lv_obj_t* s_ctxLbl = nullptr;
static TextId    s_ctxId  = TextId::CtxSnack;
static lv_obj_t* s_status = nullptr;
static TextId    s_statusId = TextId::Count;

static void bookGlyphDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e); const lv_area_t a = coords(e);
  const int cx = a.x1 + 30, top = a.y1 + 11, bot = a.y1 + 30, pw = 13;   // open book, spine at cx
  draw::fillTriangle(dc, cx, top, cx - pw, top + 3, cx - pw, bot, C_SILVER);
  draw::fillTriangle(dc, cx, top, cx - pw, bot, cx, bot, C_SILVER);
  draw::fillTriangle(dc, cx, top, cx + pw, top + 3, cx + pw, bot, C_SILVER);
  draw::fillTriangle(dc, cx, top, cx + pw, bot, cx, bot, C_SILVER);
  draw::fillRect(dc, cx, top, 1, bot - top, C_DARKGREY);
  for (int i = 0; i < 3; i++) {
    const int ly = top + 6 + i * 5;
    draw::fillRect(dc, cx - pw + 3, ly, pw - 5, 1, C_DARKGREY);
    draw::fillRect(dc, cx + 3, ly, pw - 5, 1, C_DARKGREY);
  }
}

// The BOOK hit container forwards its pressed state to the visible button.
static void bookPressStyle(lv_event_t* e) {
  lv_obj_t* vis = static_cast<lv_obj_t*>(lv_event_get_user_data(e));
  const lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_PRESSED) lv_obj_add_state(vis, LV_STATE_PRESSED);
  else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) lv_obj_remove_state(vis, LV_STATE_PRESSED);
}

static void styleButton(lv_obj_t* b, uint16_t bg) {
  lv_obj_remove_style_all(b);
  lv_obj_set_style_radius(b, 8, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(b, draw::col(bg), 0);
  lv_obj_set_style_bg_color(b, lv_color_darken(draw::col(bg), LV_OPA_30), LV_STATE_PRESSED);
  lv_obj_set_style_border_color(b, draw::col(C_WHITE), 0);
  lv_obj_set_style_border_width(b, 1, 0);
  lv_obj_set_flag(b, LV_OBJ_FLAG_SCROLLABLE, false);
}

void buildControls(lv_obj_t* screen) {
  // Meters: label + bar per stat (D6). Value/colour set only on change.
  for (int i = 0; i < 4; i++) {
    lv_obj_t* l = lv_label_create(screen);
    lv_label_set_text(l, tr(METER_TEXT[i]));
    s_meterLbl[i] = l;
    lv_obj_set_style_text_color(l, draw::col(C_WHITE), 0);
    lv_obj_set_pos(l, METER_X[i], 0);
    lv_obj_t* b = lv_bar_create(screen);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, METER_X[i] + 13, 4);
    lv_obj_set_size(b, 60, 8);
    lv_bar_set_range(b, 0, 100);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, draw::col(C_DARKGREY), 0);
    lv_obj_set_style_border_color(b, draw::col(C_WHITE), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_pad_all(b, 1, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(b, draw::col(METER_COLOR[i]), LV_PART_INDICATOR);
    s_bar[i] = b;
  }

  // Buttons: care actions fire on LV_EVENT_PRESSED (main attaches the handlers).
  for (int i = 0; i < BTN_COUNT; i++) {
    const Rect& r = BTN_RECT[i];
    if (i == BTN_BOOK) {
      // BOOK sits in a transparent hit container matching the old BOOK_HIT, so the
      // flaky panel edge still lands on it; the visible button is just art.
      lv_obj_t* hit = draw::obj(screen, BOOK_HIT.x, BOOK_HIT.y, BOOK_HIT.w, BOOK_HIT.h);
      lv_obj_set_flag(hit, LV_OBJ_FLAG_CLICKABLE, true);
      lv_obj_t* vis = draw::obj(hit, r.x - BOOK_HIT.x, r.y - BOOK_HIT.y, r.w, r.h);
      styleButton(vis, BTN_BG[i]);
      // styleButton's remove_style_all also drops the LOCAL x/y/w/h set by
      // draw::obj (LVGL 9 stores them as styles), so place + size it after.
      lv_obj_set_pos(vis, r.x - BOOK_HIT.x, r.y - BOOK_HIT.y);
      lv_obj_set_size(vis, r.w, r.h);
      lv_obj_set_flag(vis, LV_OBJ_FLAG_CLICKABLE, false);
      lv_obj_add_event_cb(vis, bookGlyphDraw, LV_EVENT_DRAW_MAIN, nullptr);
      lv_obj_add_event_cb(hit, bookPressStyle, LV_EVENT_ALL, vis);   // darken on press, like the others
      s_btn[i] = hit;
      continue;
    }
    lv_obj_t* b = lv_button_create(screen);
    styleButton(b, BTN_BG[i]);
    lv_obj_set_pos(b, r.x, r.y);
    lv_obj_set_size(b, r.w, r.h);
    lv_obj_t* l = lv_label_create(b);
    s_btnLbl[i] = l;
    lv_obj_set_style_text_color(l, draw::col(C_WHITE), 0);
    lv_obj_center(l);
    setFittedLabel(l, tr(BTN_TEXT[i]), BTN_TEXT_MAX_W);
    s_btn[i] = b;
  }

  // Context button: the one extra care action (D10); main sets its label + action.
  s_ctxBtn = lv_button_create(screen);
  styleButton(s_ctxBtn, C_NAVY);
  lv_obj_set_pos(s_ctxBtn, CTX_RECT.x, CTX_RECT.y);
  lv_obj_set_size(s_ctxBtn, CTX_RECT.w, CTX_RECT.h);
  s_ctxLbl = lv_label_create(s_ctxBtn);
  lv_obj_set_style_text_color(s_ctxLbl, draw::col(C_WHITE), 0);
  lv_obj_center(s_ctxLbl);
  setFittedLabel(s_ctxLbl, tr(s_ctxId), CTX_TEXT_MAX_W);

  // Status line: centred, on a dark chip so it reads over any biome.
  s_status = lv_label_create(screen);
  lv_obj_set_width(s_status, 300);
  lv_obj_set_style_text_align(s_status, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_color(s_status, draw::col(C_WHITE), 0);
  lv_obj_set_style_bg_opa(s_status, LV_OPA_70, 0);
  lv_obj_set_style_bg_color(s_status, draw::col(0x0000), 0);
  lv_obj_set_style_pad_all(s_status, 4, 0);
  lv_obj_set_style_radius(s_status, 6, 0);
  lv_obj_align(s_status, LV_ALIGN_TOP_MID, 0, 84);
  draw::show(s_status, false);
}

lv_obj_t* button(Btn b) { return s_btn[b]; }
lv_obj_t* ctxButton() { return s_ctxBtn; }

void setContext(TextId id) {
  s_ctxId = id;
  if (s_ctxLbl) setFittedLabel(s_ctxLbl, tr(id), CTX_TEXT_MAX_W);
}

void setStatus(TextId id) {
  s_statusId = id;
  if (!s_status) return;
  if (id == TextId::Count) { draw::show(s_status, false); return; }
  lv_label_set_text(s_status, tr(id));
  draw::show(s_status, true);
}
lv_obj_t* buttonLabel(Btn b) { return s_btnLbl[b]; }

void relabel() {
  for (int i = 0; i < 4; i++) if (s_meterLbl[i]) lv_label_set_text(s_meterLbl[i], tr(METER_TEXT[i]));
  for (int i = 0; i < BTN_COUNT; i++) if (s_btnLbl[i]) setFittedLabel(s_btnLbl[i], tr(BTN_TEXT[i]), BTN_TEXT_MAX_W);
  setContext(s_ctxId);
  setStatus(s_statusId);
}

void setMeters(uint8_t hunger, uint8_t thirst, uint8_t fun, uint8_t hygiene) {
  const uint8_t v[4] = {hunger, thirst, fun, hygiene};
  for (int i = 0; i < 4; i++) {
    if (s_meterVal[i] == v[i]) continue;
    s_meterVal[i] = v[i];
    lv_bar_set_value(s_bar[i], v[i], LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s_bar[i], draw::col(v[i] < Pet::LOW_THRESHOLD ? C_RED : METER_COLOR[i]), LV_PART_INDICATOR);
  }
}

}  // namespace ui
