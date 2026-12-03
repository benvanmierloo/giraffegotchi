#include <esp_heap_caps.h>
#include "ui.h"
#include "species/registry.h"
#include "render/compositor.h"
#include <LittleFS.h>
#include <PNGdec.h>
#include <math.h>

const Rect FEED_BTN  = {  4, 198, 60, 38};
const Rect DRINK_BTN = { 68, 198, 60, 38};
const Rect PLAY_BTN  = {132, 198, 60, 38};
const Rect CLEAN_BTN = {196, 198, 60, 38};
const Rect BOOK_BTN  = {260, 198, 60, 38};

// --- scene ---
// The scene is DRAWN only by the compositor (render/compositor): drawSceneLayers
// below paints layers L0..L7 into whatever rect is being rendered. Everything
// else here just updates mover state and marks old/new rects dirty — nothing in
// the scene writes to the panel directly any more.
static const int SUN_R = 16;   // sun/moon radius (universal, not biome-specific)

// The active biome supplies all scene props (palette, grass, trees, stars,
// fireflies) — AD-15. Null until a species declares one (guarded per use).
static const Biome* biome() { return activeSpecies().biome; }

// --- day/night palette (discrete phases) ---
// Runtime sky/ground colours, swapped by setSkyPhase(). Default = day.
uint16_t SKY_COLOR    = 0x6DBC;
uint16_t GROUND_COLOR = 0xCD4B;

// The per-phase sky/ground palette is now DATA in the active biome (AD-15);
// setSkyPhase indexes activeSpecies().biome->palette. render/scene stays the sole
// writer of the live SKY_COLOR/GROUND_COLOR + phase id (AD-10).
static SkyPhase s_phaseId = PHASE_DAY;

// Celestial body, positioned each tick by main along an arc (setCelestial). The
// layer draws the LATCHED copy (s_celDrawn*), updated + dirty-marked in
// animateScenery, so a partial re-render can never show a half-moved body.
static int  s_celX = 288, s_celY = 52;
static bool s_celSun = true;
static int  s_celDrawnX = -999, s_celDrawnY = -999;
static bool s_celDrawnSun = true;
void setCelestial(int cx, int cy, bool isSun) { s_celX = cx; s_celY = cy; s_celSun = isSun; }

static uint32_t s_phase = 0;                 // breeze phase (ms); set each frame by main
void uiSetPhase(uint32_t now) { s_phase = now; }

static bool overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
  return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}
static bool inClip(const compositor::Clip& k, int x, int y, int w, int h) {
  return overlap(k.x, k.y, k.w, k.h, x, y, w, h);
}

// Draw the sun (warm yellow) or crescent moon at (cx,cy). The moon's bite uses
// SKY_COLOR; it is drawn before clouds/trees (L2), so it only ever bites sky/stars.
static void drawCelestialAt(TFT_eSPI& tft, int cx, int cy, bool sun) {
  if (sun) {
    tft.fillCircle(cx, cy, SUN_R, 0xFEC0);              // warm yellow
    tft.fillCircle(cx - 4, cy - 4, SUN_R / 2, 0xFF30);  // highlight
  } else {
    tft.fillCircle(cx, cy, SUN_R, 0xE73C);              // pale moon
    tft.fillCircle(cx + 6, cy - 3, SUN_R, SKY_COLOR);   // crescent bite
  }
}

// Bounding box of the celestial body INCLUDING the crescent bite (centre
// (cx+6,cy-3), r16 -> reaches cx+22 / cy-19). Used for both marking and culling,
// so the bite can never paint outside a rect that was marked for it.
static void celestialBox(int cx, int cy, int& x, int& y, int& w, int& h) {
  x = cx - SUN_R - 1; y = cy - SUN_R - 4; w = 2 * SUN_R + 8; h = 2 * SUN_R + 5;
}

static int treeSway(int) { return 0; }   // sway disabled — trees stand still

// The savanna's acacia — the giraffe biome's tree-draw hook (AD-15). Referenced
// by species/giraffe.cpp SAVANNA.treeDraw. External linkage so the descriptor can
// point to it.
void drawAcaciaTree(TFT_eSPI& tft, int bx, int by) {
  const int sw = treeSway(bx);
  tft.fillRect(bx - 2, by - 42, 4, 42, 0x6A40);                 // trunk (still)
  tft.drawLine(bx, by - 40, bx - 9 + sw, by - 48, 0x6A40);      // branches follow canopy
  tft.drawLine(bx, by - 40, bx + 9 + sw, by - 48, 0x6A40);
  tft.fillRect(bx - 22 + sw, by - 54, 44, 9, 0x33A0);           // flat-top canopy
  tft.fillRect(bx - 17 + sw, by - 58, 34, 6, 0x3BC0);
  tft.fillRect(bx - 10 + sw, by - 61, 20, 4, 0x4440);
}
static void treeBox(const TreePos& t, int& x, int& y, int& w, int& h) { x = t.x - 25; y = t.baseY - 62; w = 50; h = 62; }

// Clouds + birds drift through the sky. Pure state here; the compositor draws
// them (L4/L5) wherever a rendered rect overlaps, including behind the pet.
static int  s_cloudX[2] = {-999, -999};
static int  s_birdX[3]  = {-999, -999, -999};
static bool s_birdUp[3] = {false, false, false};
static const int CLOUD_Y[2] = {50, 72};
static const int BIRD_Y[3]  = {58, 86, 66};

static void drawCloud(TFT_eSPI& tft, int x, int y) {
  const int dx[4] = {7, 18, 28, 17}, dy[4] = {4, 3, 4, 7};
  const int rx[4] = {8, 10, 7, 20},  ry[4] = {4, 5, 4, 2};
  for (int k = 0; k < 4; k++)
    tft.fillEllipse(x + dx[k], y + dy[k], rx[k], ry[k], 0xF79E);
}
static compositor::DirtyRect cloudBox(int x, int y) { return { (int16_t)(x - 4), (int16_t)(y - 3), 44, 16 }; }

static void drawBird(TFT_eSPI& tft, int x, int y, bool up) {
  const uint16_t c = 0x4208;
  if (up) { tft.drawLine(x, y + 2, x + 3, y - 1, c); tft.drawLine(x + 3, y - 1, x + 6, y + 2, c); }
  else    { tft.drawLine(x, y,     x + 3, y + 2, c); tft.drawLine(x + 3, y + 2, x + 6, y,     c); }
}
static compositor::DirtyRect birdBox(int x, int y) { return { (int16_t)(x - 1), (int16_t)(y - 3), 10, 8 }; }

// Grass sway is LATCHED per blade (the tip offset is computed once per frame in
// animateScenery and the blade is marked only when it changes); the layer draws
// the latched offset, so a neighbouring rect can't re-render half a blade at a
// newer phase. Blades past the cap are computed live and marked every frame.
static const int MAX_BLADES = 32;
static int8_t s_bladeDx[MAX_BLADES];
static bool   s_bladeInit = false;

static int bladeDxLive(const Blade& b) {
  return (int)(b.amp * sinf((s_phase + b.x * 9) / 360.0f));   // x-shifted phase -> ripple
}
static void bladeBox(const Blade& b, int& x, int& y, int& w, int& h) {
  x = b.x - (b.amp + 3); y = b.y - b.h - 1; w = 2 * (b.amp + 3); h = b.h + 2;
}
// Draw a blade with tip offset dx at its screen position, rows shifted up by oy.
static void drawBlade(TFT_eSPI& tft, const Blade& b, int dx, int oy) {
  const int bx = b.x, by = b.y - oy;
  tft.drawLine(bx, by, bx - 2 + dx, by - b.h + 2, b.c);
  tft.drawLine(bx, by, bx     + dx, by - b.h,     b.c);
  tft.drawLine(bx, by, bx + 2 + dx, by - b.h + 2, b.c);
}

// --- ambient critters (time-of-day aware) ---
// Fireflies blink in the open sky at dusk/night; a butterfly wanders low across
// the sky by day (passing behind the pet, like the birds). State only; drawn by
// the compositor (L6).
static const int MAX_FF = 12;   // firefly render-state cap (positions come from the biome)
static int  s_ffX[MAX_FF]     = {0};
static int  s_ffY[MAX_FF]     = {0};
static bool s_ffShown[MAX_FF] = {false};
static int  s_flutterX = -999, s_flutterY = 0;   // wandering daytime butterfly
static bool s_flutterFlap = false;               // latched wing state (marked on change)

static compositor::DirtyRect ffBox(int x, int y)      { return { (int16_t)(x - 2),  (int16_t)(y - 2), 5, 5 }; }
static compositor::DirtyRect flutterBox(int x, int y) { return { (int16_t)(x - 15), (int16_t)(y - 9), 31, 20 }; }
static void markBox(const compositor::DirtyRect& r) { compositor::markDirty(r.x, r.y, r.w, r.h); }

static void animateCritters() {
  const bool night = (s_phaseId == PHASE_DUSK || s_phaseId == PHASE_NIGHT);
  const bool day   = (s_phaseId >= PHASE_DAWN && s_phaseId <= PHASE_AFTERNOON);
  const Biome* bio = biome();

  // Fireflies: gentle drift + blink. Only a SHOWN firefly needs its pixels
  // repainted, so an unlit one moves silently.
  const int ffn = bio ? (bio->ffN < MAX_FF ? bio->ffN : MAX_FF) : 0;
  for (int i = 0; i < ffn; i++) {
    const int nx = bio->fireflies[i].x + (int)(6.0f * sinf((s_phase + i * 900)  / 700.0f));
    const int ny = bio->fireflies[i].y + (int)(4.0f * sinf((s_phase + i * 1300) / 500.0f));
    const bool lit = night && (sinf((s_phase + i * 1700) / 420.0f) > 0.25f);
    if (nx != s_ffX[i] || ny != s_ffY[i] || lit != s_ffShown[i]) {
      if (s_ffShown[i] && lit) compositor::markMoved(ffBox(s_ffX[i], s_ffY[i]), ffBox(nx, ny));
      else if (s_ffShown[i])   markBox(ffBox(s_ffX[i], s_ffY[i]));
      else if (lit)            markBox(ffBox(nx, ny));
      s_ffX[i] = nx; s_ffY[i] = ny; s_ffShown[i] = lit;
    }
  }

  // Daytime butterfly: drifts across; ducks BEHIND the pet where it crosses the
  // box (L6 is below the pet layer).
  if (day) {
    const int  nx   = (int)((s_phase / 45) % 360) - 20;
    const int  ny   = 130 + (int)(8.0f * sinf(s_phase / 260.0f));
    const bool flap = (s_phase / 120) & 1;
    if (nx != s_flutterX || ny != s_flutterY || flap != s_flutterFlap) {
      if (s_flutterX > -900) compositor::markMoved(flutterBox(s_flutterX, s_flutterY), flutterBox(nx, ny));
      else                   markBox(flutterBox(nx, ny));
      s_flutterX = nx; s_flutterY = ny; s_flutterFlap = flap;
    }
  } else if (s_flutterX > -900) {                 // leaving day -> repaint where it was
    markBox(flutterBox(s_flutterX, s_flutterY));
    s_flutterX = -999;
  }
}

// Advance the scenery state for this frame and mark what changed. Draws nothing:
// the compositor paints every changed rect once, with its final pixels.
void animateScenery(TFT_eSPI&) {
  const Biome* bio = biome();
  if (!s_bladeInit) { for (int i = 0; i < MAX_BLADES; i++) s_bladeDx[i] = 127; s_bladeInit = true; }
  if (bio) for (int i = 0; i < bio->grassN; i++) {
    const Blade& b = bio->grass[i];
    const int dx = bladeDxLive(b);
    if (i < MAX_BLADES) {
      if (s_bladeDx[i] == dx) continue;
      s_bladeDx[i] = (int8_t)dx;
    }
    int x, y, w, h; bladeBox(b, x, y, w, h);
    compositor::markDirty(x, y, w, h);
  }

  // Clouds drift slowly.
  for (int i = 0; i < 2; i++) {
    const int nx = (int)((s_phase / 70 + i * 190) % 400) - 40;
    if (nx != s_cloudX[i]) {
      if (s_cloudX[i] > -900) compositor::markMoved(cloudBox(s_cloudX[i], CLOUD_Y[i]), cloudBox(nx, CLOUD_Y[i]));
      else                    markBox(cloudBox(nx, CLOUD_Y[i]));
      s_cloudX[i] = nx;
    }
  }

  // Birds fly and flap.
  for (int i = 0; i < 3; i++) {
    const int  nx = (int)((s_phase / 28 + i * 140) % 380) - 20;
    const bool up = ((s_phase / 160 + i) & 1);
    if (nx != s_birdX[i] || up != s_birdUp[i]) {
      if (s_birdX[i] > -900) compositor::markMoved(birdBox(s_birdX[i], BIRD_Y[i]), birdBox(nx, BIRD_Y[i]));
      else                   markBox(birdBox(nx, BIRD_Y[i]));
      s_birdX[i] = nx;
      s_birdUp[i] = up;
    }
  }

  // Sun/moon arc: latch the new position (or sun<->moon swap) and mark old + new.
  // Trees re-occlude it for free (L3 is above L2).
  if (s_celX != s_celDrawnX || s_celY != s_celDrawnY || s_celSun != s_celDrawnSun) {
    int nx, ny, nw, nh; celestialBox(s_celX, s_celY, nx, ny, nw, nh);
    const compositor::DirtyRect nr = { (int16_t)nx, (int16_t)ny, (int16_t)nw, (int16_t)nh };
    if (s_celDrawnX > -900) {
      int ox, oy, ow, oh; celestialBox(s_celDrawnX, s_celDrawnY, ox, oy, ow, oh);
      compositor::markMoved({ (int16_t)ox, (int16_t)oy, (int16_t)ow, (int16_t)oh }, nr);
    } else {
      markBox(nr);
    }
    s_celDrawnX = s_celX; s_celDrawnY = s_celY; s_celDrawnSun = s_celSun;
  }

  animateCritters();
}

// Poop sits at fixed ground spots; the count is cached so the poop layer (L7) can
// draw the coils under anything rendered over them. drawPoops owns the count.
static const int POOP_X[Pet::MAX_POOP] = {48, 48, 264, 264};
static const int POOP_Y[Pet::MAX_POOP] = {162, 186, 162, 186};
static uint8_t   s_poopCount = 0;
static void drawPoop(TFT_eSPI& tft, int x, int y);   // defined below
static void poopBox(int i, int& x, int& y, int& w, int& h) { x = POOP_X[i] - 13; y = POOP_Y[i] - 15; w = 26; h = 22; }

// Scene layers L0..L7 for one compositor rect (see render/compositor.h). Every
// layer is culled by its bounds against the clip and drawn at (x, y - k.oy).
// Pure: reads only latched state, so running it per strip / per rect is safe.
void drawSceneLayers(TFT_eSPI& c, const compositor::Clip& k) {
  const int oy = k.oy, y1 = k.y + k.h, hz = horizonY();

  // L0 sky above the horizon, ground below
  if (k.y < hz) c.fillRect(k.x, k.y - oy, k.w, min(y1, hz) - k.y, SKY_COLOR);
  if (y1 > hz)  { const int gy = max(k.y, hz); c.fillRect(k.x, gy - oy, k.w, y1 - gy, GROUND_COLOR); }

  const Biome* bio = biome();

  // L1 stars (night only)
  if (s_phaseId == PHASE_NIGHT && bio)
    for (int i = 0; i < bio->starN; i++)
      if (inClip(k, bio->stars[i].x, bio->stars[i].y, 1, 1))
        c.drawPixel(bio->stars[i].x, bio->stars[i].y - oy, 0xFFFF);

  // L2 sun / moon
  if (s_celDrawnX > -900) {
    int x, y, w, h; celestialBox(s_celDrawnX, s_celDrawnY, x, y, w, h);
    if (inClip(k, x, y, w, h)) drawCelestialAt(c, s_celDrawnX, s_celDrawnY - oy, s_celDrawnSun);
  }

  // L3 trees
  if (bio && bio->treeDraw)
    for (int i = 0; i < bio->treeN; i++) {
      int x, y, w, h; treeBox(bio->trees[i], x, y, w, h);
      if (inClip(k, x, y, w, h)) bio->treeDraw(c, bio->trees[i].x, bio->trees[i].baseY - oy);
    }

  // L4 clouds
  for (int i = 0; i < 2; i++) {
    if (s_cloudX[i] <= -900) continue;
    const compositor::DirtyRect r = cloudBox(s_cloudX[i], CLOUD_Y[i]);
    if (inClip(k, r.x, r.y, r.w, r.h)) drawCloud(c, s_cloudX[i], CLOUD_Y[i] - oy);
  }

  // L5 birds
  for (int i = 0; i < 3; i++) {
    if (s_birdX[i] <= -900) continue;
    const compositor::DirtyRect r = birdBox(s_birdX[i], BIRD_Y[i]);
    if (inClip(k, r.x, r.y, r.w, r.h)) drawBird(c, s_birdX[i], BIRD_Y[i] - oy, s_birdUp[i]);
  }

  // L6 critters: fireflies, then the daytime butterfly
  const Biome* ffBio = biome();
  const int ffDrawN = ffBio ? (ffBio->ffN < MAX_FF ? ffBio->ffN : MAX_FF) : 0;   // a swap can shrink the count
  for (int i = 0; i < ffDrawN; i++) {
    if (!s_ffShown[i]) continue;
    const compositor::DirtyRect r = ffBox(s_ffX[i], s_ffY[i]);
    if (!inClip(k, r.x, r.y, r.w, r.h)) continue;
    c.fillCircle(s_ffX[i], s_ffY[i] - oy, 1, 0xC7E0);
    c.drawPixel(s_ffX[i], s_ffY[i] - oy, 0xFFE0);
  }
  if (s_flutterX > -900) {
    const compositor::DirtyRect r = flutterBox(s_flutterX, s_flutterY);
    if (inClip(k, r.x, r.y, r.w, r.h)) drawButterfly(c, s_flutterX, s_flutterY - oy, s_flutterFlap);
  }

  // L7 poop (behind the grass), then grass
  for (int i = 0; i < s_poopCount && i < Pet::MAX_POOP; i++) {
    int x, y, w, h; poopBox(i, x, y, w, h);
    if (inClip(k, x, y, w, h)) drawPoop(c, POOP_X[i], POOP_Y[i] - oy);
  }
  if (bio)
    for (int i = 0; i < bio->grassN; i++) {
      const Blade& b = bio->grass[i];
      int x, y, w, h; bladeBox(b, x, y, w, h);
      if (!inClip(k, x, y, w, h)) continue;
      const int dx = (i < MAX_BLADES && s_bladeInit && s_bladeDx[i] != 127) ? s_bladeDx[i] : bladeDxLive(b);
      drawBlade(c, b, dx, oy);
    }
}

// Full-screen repaint (phase change / swap / boot): one composited pass, every
// pixel lands once with its final value. Meters/buttons are redrawn by the caller.
void drawScene(TFT_eSPI& tft) {
  // Re-latch the per-blade sway + sun/moon to "now" first (the whole screen is
  // about to be painted, so nothing needs marking) — after a species swap the
  // latches still hold the previous biome's values.
  const Biome* bio = biome();
  for (int i = 0; i < MAX_BLADES; i++)
    s_bladeDx[i] = (bio && i < bio->grassN) ? (int8_t)bladeDxLive(bio->grass[i]) : 127;
  s_bladeInit = true;
  s_celDrawnX = s_celX; s_celDrawnY = s_celY; s_celDrawnSun = s_celSun;
  for (int i = 0; i < MAX_FF; i++) s_ffShown[i] = false;   // previous biome's fireflies; re-lit next tick
  compositor::renderNow(tft, 0, 0, 320, 240);
}

// The universal erase for the remaining LEGACY direct writers (kite, kick ball,
// clean sparkles, daydream direct part): render the rect through the compositor
// immediately, so it restores clouds/birds/sun/pet too — not just a flat fill.
void restoreBg(TFT_eSPI& tft, int x, int y, int w, int h) {
  compositor::renderNow(tft, x, y, w, h);
}

// Geometry now comes from the active descriptor (ui.h accessors) — no compile-
// time giraffe constants remain.

// PNGdec uses a C-style draw callback that can't capture, so targets are
// file-static. If g_buf is set, decode writes into that spriteW()*spriteH() buffer;
// otherwise it pushes straight to g_tft at the on-screen offset. g_bufW is the
// active-width row stride, set per-decode by the render*ToBuffer entry points.
static PNG png;
static TFT_eSPI* g_tft = nullptr;
static uint16_t* g_buf = nullptr;
static int g_bufW = 0;             // row stride for g_buf; set before each buffered decode

// Max scratch-row width: the panel is 320 wide, so no on-screen sprite row can
// exceed it. Not a giraffe geometry constant — a global upper bound.
static const int MAX_SPRITE_W = 320;

static int pngDraw(PNGDRAW* pDraw) {
  uint16_t line[MAX_SPRITE_W];
  // A mis-sized asset must not overflow the stack line or the target buffer's row
  // stride — abort the decode instead of corrupting the heap (device freeze).
  if (pDraw->iWidth > MAX_SPRITE_W || (g_buf && pDraw->iWidth > g_bufW)) return 0;
  png.getLineAsRGB565(pDraw, line, PNG_RGB565_LITTLE_ENDIAN, 0xffffffff);
  if (g_buf) memcpy(&g_buf[pDraw->y * g_bufW], line, pDraw->iWidth * sizeof(uint16_t));
  else       g_tft->pushImage(spriteX(), spriteY() + pDraw->y, pDraw->iWidth, 1, line);
  return 1;  // continue decoding
}

// Pose name for an emotion (no species-specific literal — the folder comes from
// the active descriptor). Kept in sync with the giraffe's sprite set.
static const char* emotionPose(Emotion emotion) {
  switch (emotion) {
    case Emotion::Hungry:  return "hungry";
    case Emotion::Sad:     return "sad";
    case Emotion::Excited: return "excited";
    case Emotion::Sleepy:  return "sleepy";
    case Emotion::Sick:    return "sick";
    case Emotion::Reading: return "reading";
    case Emotion::Thirsty: return "thirsty";
    case Emotion::Bored:   return "bored";
    case Emotion::Dirty:   return "dirty";
    case Emotion::Happy:
    default:               return "happy";
  }
}

// Resolve a sprite path for the ACTIVE species from its asset folder + pose name
// (AD-11/AD-14): "<folder>/<pose>.png", e.g. "/giraffe/happy.png". `out` must
// hold the formatted path.
static void poseToPath(char* out, size_t n, const char* pose) {
  snprintf(out, n, "%s/%s.png", activeSpecies().assetFolder, pose);
}

// Decode a PNG at `path` to the currently-selected target (g_tft or g_buf).
// Stream the PNG straight from LittleFS through PNGdec's file callbacks — no
// whole-file malloc. Pose PNGs are ~8 KB and the heap's largest free block after
// the 48 KB compositor canvas is only ~16 KB (~8 KB once the dream cache is up),
// so buffering the file first made larger sprites (the panda's) fail to decode.
// One decode at a time (single static `png`), so one static File suffices.
static File s_pngFile;
static void* pngOpen(const char* path, int32_t* size) {
  s_pngFile = LittleFS.open(path, "r");
  if (!s_pngFile) return nullptr;
  *size = (int32_t)s_pngFile.size();
  return &s_pngFile;
}
static void pngClose(void* h) { if (h) static_cast<File*>(h)->close(); }
static int32_t pngRead(PNGFILE* pf, uint8_t* buf, int32_t len) {
  File* f = static_cast<File*>(pf->fHandle);
  const int32_t n = (int32_t)f->read(buf, len);
  pf->iPos = (int32_t)f->position();
  return n;
}
static int32_t pngSeek(PNGFILE* pf, int32_t pos) {
  File* f = static_cast<File*>(pf->fHandle);
  if (!f->seek(pos)) return -1;
  pf->iPos = pos;
  return pos;
}

static bool decodePng(const char* path) {
  if (png.open(path, pngOpen, pngClose, pngRead, pngSeek, pngDraw) != PNG_SUCCESS) {
    Serial.printf("[png] %s: open failed (missing on FS?)\n", path);
    return false;
  }
  const int rc = png.decode(nullptr, 0);
  png.close();
  if (rc != PNG_SUCCESS) Serial.printf("[png] %s: decode error %d\n", path, rc);
  return rc == PNG_SUCCESS;
}

static bool decodeGiraffe(Emotion emotion) {
  char path[48];
  poseToPath(path, sizeof(path), emotionPose(emotion));
  return decodePng(path);
}

void drawGiraffe(TFT_eSPI& tft, Emotion emotion) {
  g_buf = nullptr;
  g_tft = &tft;
  if (decodeGiraffe(emotion)) return;

  // Fallback if the asset is missing/unreadable — visible, not a blank screen.
  restoreBg(tft, spriteX(), spriteY(), spriteW(), spriteH());
  tft.setTextColor(TFT_RED, BG_COLOR);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("giraffe png missing", spriteX() + spriteW() / 2, spriteY() + spriteH() / 2, 2);
}

// Decode the emotion into a caller-provided spriteW()*spriteH() buffer (same pixel
// data as the on-screen draw). Returns false if the asset can't be read.
bool renderGiraffeToBuffer(uint16_t* dst, Emotion emotion) {
  g_buf = dst; g_bufW = spriteW();
  const bool ok = decodeGiraffe(emotion);
  g_buf = nullptr;
  return ok;
}

// Decode an arbitrary sprite PNG (by path) into a w-wide buffer — used for frames
// that aren't pet emotions (alternate happy faces, kick poses, the beach ball).
bool renderSpriteToBuffer(uint16_t* dst, const char* path, int w) {
  if (w < 0) w = spriteW();     // default: the active species' width
  g_buf = dst; g_bufW = w;
  const bool ok = decodePng(path);
  g_buf = nullptr;
  return ok;
}

// Decode a sprite by POSE NAME for the active species (path resolved from the
// descriptor's asset folder) — the non-emotion frames (happy rotation, idle
// tics, kick poses, dead) go through here so no path literal lives in main.
bool renderPoseToBuffer(uint16_t* dst, const char* pose, int w) {
  char path[48];
  poseToPath(path, sizeof(path), pose);
  return renderSpriteToBuffer(dst, path, w);
}

static void drawMeter(TFT_eSPI& tft, int cellX, uint8_t value, uint16_t color, const char* label) {
  // bh halved (12 -> 6) for a slimmer status bar; by nudged so the thinner bar
  // stays vertically centred against the FONT2 label. y raised 8 -> 2 (up half the
  // old bar height) so the slimmer group hugs the top, clear of the pet.
  const int y = 2, bx = cellX + 14, bw = 58, bh = 6, by = y + 5;
  tft.setTextColor(TFT_WHITE, BG_COLOR);
  tft.setTextDatum(TL_DATUM);
  tft.drawString(label, cellX, y, 2);
  tft.drawRect(bx - 1, by - 1, bw + 2, bh + 2, TFT_WHITE);
  const int fill = (int)value * bw / 100;
  tft.fillRect(bx, by, fill, bh, value < Pet::LOW_THRESHOLD ? TFT_RED : color);
  tft.fillRect(bx + fill, by, bw - fill, bh, TFT_DARKGREY);
}

void drawMeters(TFT_eSPI& tft, uint8_t hunger, uint8_t thirst, uint8_t fun, uint8_t hygiene) {
  drawMeter(tft, 2,   hunger,  TFT_GREEN,   "H");
  drawMeter(tft, 80,  thirst,  TFT_CYAN,    "T");
  drawMeter(tft, 158, fun,     TFT_YELLOW,  "F");
  drawMeter(tft, 236, hygiene, TFT_MAGENTA, "C");
}

static void drawTextBtn(TFT_eSPI& tft, const Rect& b, const char* label, uint16_t bg) {
  tft.fillRoundRect(b.x, b.y, b.w, b.h, 8, bg);
  tft.drawRoundRect(b.x, b.y, b.w, b.h, 8, TFT_WHITE);
  tft.setTextColor(TFT_WHITE);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(label, b.x + b.w / 2, b.y + b.h / 2, 2);
}

void drawFood(TFT_eSPI& tft, int x, int y, int r) {
  if (r <= 0) return;
  tft.fillCircle(x, y, r, TFT_RED);
  tft.fillCircle(x - r / 3, y - r / 3, r / 4 + 1, 0xFBCC);            // shine
  tft.drawFastVLine(x, y - r - 3, 4, 0x6300);                        // stem
  tft.fillTriangle(x + 1, y - r - 2, x + 7, y - r - 5, x + 4, y - r + 1, TFT_GREEN);  // leaf
}

void drawDrink(TFT_eSPI& tft, int cx, int cy, int fillPct) {
  const int w = 18, h = 24;
  const int x = cx - w / 2, y = cy - h / 2;
  const int wh = (h - 4) * fillPct / 100;                            // water height
  tft.fillRect(x + 2, y + h - 2 - wh, w - 4, wh, 0x047F);            // water (blue)
  if (wh > 2) tft.drawFastHLine(x + 2, y + h - 2 - wh, w - 4, TFT_CYAN);  // surface
  tft.drawRect(x, y, w, h, TFT_WHITE);                               // glass
  tft.drawRect(x + 1, y, w - 2, h, 0xC618);
}

void drawBall(TFT_eSPI& tft, int x, int y, int r) {
  tft.fillCircle(x, y, r, TFT_RED);
  tft.drawFastHLine(x - r, y, 2 * r + 1, TFT_WHITE);                 // stripe
  tft.fillCircle(x - r / 3, y - r / 3, r / 4 + 1, 0xFFFF);           // shine
}

void drawSparkle(TFT_eSPI& tft, int x, int y, int s, uint16_t color) {
  if (s <= 0) return;
  tft.drawFastVLine(x, y - s, 2 * s + 1, color);
  tft.drawFastHLine(x - s, y, 2 * s + 1, color);
  const int d = s / 2;                                              // shorter diagonals
  tft.drawLine(x - d, y - d, x + d, y + d, color);
  tft.drawLine(x - d, y + d, x + d, y - d, color);
}

void drawButterfly(TFT_eSPI& c, int x, int y, bool flapOpen) {
  const uint16_t wing = 0xFC60;          // warm orange
  const uint16_t edge = 0x6180;          // dark body/antennae
  const int wf = flapOpen ? 7 : 3;       // wing half-width (flaps wide/narrow)
  const int wh = flapOpen ? 4 : 6;       // taller when folded
  c.fillEllipse(x - wf, y - 1, wf, wh, wing);          // upper wings
  c.fillEllipse(x + wf, y - 1, wf, wh, wing);
  c.fillEllipse(x - wf + 1, y + 3, wf - 1, wh - 1, wing);  // lower wings
  c.fillEllipse(x + wf - 1, y + 3, wf - 1, wh - 1, wing);
  c.drawFastVLine(x, y - 5, 11, edge);                 // body
  c.drawPixel(x - 1, y - 6, edge);                     // antennae
  c.drawPixel(x + 1, y - 6, edge);
}

void drawBubble(TFT_eSPI& c, int x, int y, int r) {
  c.drawCircle(x, y, r, 0xCE79);                       // pale blue-white ring
  c.drawPixel(x - r / 2, y - r / 2, TFT_WHITE);        // highlight
}

// Compact kite (~15px tall) so it + its erase box fit the narrow sky gap between
// the meters (y<=24) and the clouds (y>=43).
void drawKite(TFT_eSPI& c, int x, int y, int tailPhase) {
  c.fillTriangle(x, y - 5, x - 5, y, x + 5, y, 0xF800);    // red upper sail
  c.fillTriangle(x - 5, y, x + 5, y, x, y + 7, 0xFFE0);    // yellow lower sail
  c.drawLine(x, y - 5, x, y + 7, 0x4208);                  // spine
  c.drawLine(x - 5, y, x + 5, y, 0x4208);                  // spar
  const int tx = x + ((tailPhase & 1) ? 2 : -2);           // single tail bow
  c.fillTriangle(x - 2, y + 7, x + 2, y + 7, tx, y + 10, 0xFB40);
}

static void drawBookGlyph(TFT_eSPI& tft, const Rect& b) {
  // open-book glyph centered in the button
  const int cx = b.x + b.w / 2;       // spine x
  const int top = b.y + 11;
  const int bot = b.y + 30;
  const int pw = 13;                   // page half-width
  tft.fillTriangle(cx, top, cx - pw, top + 3, cx - pw, bot, TFT_SILVER);
  tft.fillTriangle(cx, top, cx - pw, bot, cx, bot, TFT_SILVER);
  tft.fillTriangle(cx, top, cx + pw, top + 3, cx + pw, bot, TFT_SILVER);
  tft.fillTriangle(cx, top, cx + pw, bot, cx, bot, TFT_SILVER);
  tft.drawFastVLine(cx, top, bot - top, TFT_DARKGREY);
  for (int i = 0; i < 3; i++) {
    const int ly = top + 6 + i * 5;
    tft.drawFastHLine(cx - pw + 3, ly, pw - 5, TFT_DARKGREY);
    tft.drawFastHLine(cx + 3, ly, pw - 5, TFT_DARKGREY);
  }
}

void drawButtons(TFT_eSPI& tft) {
  drawTextBtn(tft, FEED_BTN,  "FEED",  TFT_DARKGREEN);
  drawTextBtn(tft, DRINK_BTN, "DRINK", 0x019F);   // blue
  drawTextBtn(tft, PLAY_BTN,  "PLAY",  0xC300);   // orange
  drawTextBtn(tft, CLEAN_BTN, "CLEAN", 0x6810);   // purple
  tft.fillRoundRect(BOOK_BTN.x, BOOK_BTN.y, BOOK_BTN.w, BOOK_BTN.h, 8, TFT_NAVY);
  tft.drawRoundRect(BOOK_BTN.x, BOOK_BTN.y, BOOK_BTN.w, BOOK_BTN.h, 8, TFT_WHITE);
  drawBookGlyph(tft, BOOK_BTN);
}

static void drawPoop(TFT_eSPI& tft, int x, int y) {
  tft.fillEllipse(x,     y,     11, 5, 0x6B40);   // base coil (brown)
  tft.fillEllipse(x - 1, y - 6,  8, 4, 0x7BC0);
  tft.fillEllipse(x,     y - 11, 5, 3, 0x9CC0);
}

// Set the poop count; the poop layer (L7) draws it. Slots are marked dirty, so the
// change lands in the next composited frame with grass correctly in front.
void drawPoops(TFT_eSPI&, uint8_t count) {
  s_poopCount = count;
  for (int i = 0; i < Pet::MAX_POOP; i++) {
    int x, y, w, h; poopBox(i, x, y, w, h);
    compositor::markDirty(x, y, w, h);
  }
}

// --- day/night cycle ---
void setSkyPhase(SkyPhase p) {
  s_phaseId = p;
  const Biome* b = activeSpecies().biome;   // palette table travels with the species (AD-15)
  if (b) { SKY_COLOR = b->palette[p].sky; GROUND_COLOR = b->palette[p].ground; }
  // caller repaints (drawScene) — the whole screen is re-composited in the new colours
}

SkyPhase currentSkyPhase() { return s_phaseId; }
