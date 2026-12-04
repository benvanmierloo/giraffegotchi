#pragma once
// The glyph ranges converted into the Fredoka bitmap fonts (candy-redesign D2/D11).
// ONE source of truth: tools/fonts.sh reads FONT_RANGES from this file, and
// test_text checks every table string against FONT_RANGE_LIST. Change the range
// only here, then run `bun run fonts`.
#include <stdint.h>

#define FONT_RANGES "0x20-0x7E,0xC0-0xFF,0x2018-0x2019"

struct FontRange { uint32_t lo, hi; };
static const FontRange FONT_RANGE_LIST[] = {
  {0x20, 0x7E},      // printable ASCII
  {0xC0, 0xFF},      // Latin-1 letters (the whole block)
  {0x2018, 0x2019},  // curly quotes
};
