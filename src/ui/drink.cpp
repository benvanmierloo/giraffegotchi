#include "drink.h"
#include "../render/draw.h"

// The drink: a pixel-art tumbler (20x26) with a striped straw, in the props'
// style (near-black outline, flat fills, a shine). `w` is the glass inside: water
// below the level (its top row the lighter surface), empty glass above it; `h`
// is the shine, `p` the straw seen through the glass. Drawn as runs of one colour
// per row, identical rows merged into one taller rect: 70-85 culled rects a
// redraw (the old glass was 9); it redraws only when it moves or the level
// drops. LVGL + render/draw only: the simulator builds it too.
static const int DRINK_W = 20, DRINK_H = 26, DRINK_WTOP = 7, DRINK_WBOT = 23;   // water rows
static const char* const DRINK_ROWS[DRINK_H] = {
  "..............KKKK..",
  ".............KsSSsK.",
  "............KsKKKK..",
  "...........KSK......",
  "...........KSK......",
  "..KKKKKKKKKKsKKKKK..",
  ".KrrrrrrrrrrsrrrrrK.",
  ".KwwwwwwwwwwwwwwwwK.",
  ".KwhwwwwwwwwpwwwwwK.",
  ".KwhwwwwwwwwpwwwwwK.",
  "..KwhwwwwwwwpwwwwwK.",
  "..KwhwwwwwwwpwwwwK..",
  "..KwhwwwwwwwpwwwwK..",
  "..KwhwwwwwwwpwwwwK..",
  "..KwhwwwwwwwpwwwwK..",
  "..KwhwwwwwwwpwwwwK..",
  "..KwhwwwwwwwpwwwwK..",
  "..KwhwwwwwwwpwwwwK..",
  "...KwhwwwwwwpwwwwK..",
  "...KwhwwwwwwpwwwK...",
  "...KwhwwwwwwpwwwK...",
  "...KwhwwwwwwpwwwK...",
  "...KwwwwwwwwpwwwK...",
  "...KwwwwwwwwpwwwK...",
  "...KbbbbbbbbbbbbK...",
  "....KbbbbbbbbbbK....",
};

static uint16_t drinkColour(char c, int row, int level) {
  const bool wet = row >= level, surface = row == level;
  switch (c) {
    case 'K': return 0x18A2;                                    // outline
    case 'r': return 0xEFDF;                                    // rim
    case 'b': return 0xB6BD;                                    // thick glass base
    case 's': return 0xF2AF;                                    // straw stripes
    case 'S': return 0xFF9E;
    case 'p': return wet ? 0xF4B6 : 0xFE5A;                     // straw through water / glass
    case 'h': return wet ? 0xA6BF : 0xFFFF;                     // shine
    case 'w': return surface ? 0xA6BF : wet ? 0x5D5E : 0xD77F;  // surface / water / empty glass
    default:  return 0;
  }
}

// Row y and row y2 draw the same pixels (so one taller rect covers both).
static bool sameRow(int y, int y2, int level) {
  for (int x = 0; x < DRINK_W; x++) {
    const char a = DRINK_ROWS[y][x], b = DRINK_ROWS[y2][x];
    if ((a == '.') != (b == '.')) return false;
    if (a != '.' && drinkColour(a, y, level) != drinkColour(b, y2, level)) return false;
  }
  return true;
}

void drawDrink(DrawCtx& dc, int cx, int cy, int fillPct) {
  const int x0 = cx - DRINK_W / 2, y0 = cy - DRINK_H / 2;
  const int rows = DRINK_WBOT - DRINK_WTOP + 1;
  const int pct = fillPct < 0 ? 0 : fillPct > 100 ? 100 : fillPct;
  const int level = DRINK_WBOT + 1 - (rows * pct + 50) / 100;   // first wet row
  for (int y = 0; y < DRINK_H;) {
    int h = 1;                                                    // identical rows below: one taller rect
    while (y + h < DRINK_H && sameRow(y, y + h, level)) h++;
    const char* r = DRINK_ROWS[y];
    for (int x = 0; x < DRINK_W;) {
      if (r[x] == '.') { x++; continue; }
      const uint16_t c = drinkColour(r[x], y, level);
      int e = x + 1;
      while (e < DRINK_W && r[e] != '.' && drinkColour(r[e], y, level) == c) e++;
      draw::fillRect(dc, x0 + x, y0 + y, e - x, h, c);
      x = e;
    }
    y += h;
  }
}
