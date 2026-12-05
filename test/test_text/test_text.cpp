#include <unity.h>
#include <stdio.h>
#include "core/text.h"
#include "core/font_range.h"

static Lang s_bootLang;   // language() before any test touched it = the compiled default

void setUp(void) { setLanguage(Lang::NL); }
void tearDown(void) {}

void test_default_language_is_dutch(void) {
  TEST_ASSERT_EQUAL(int(Lang::NL), int(s_bootLang));
  TEST_ASSERT_EQUAL_STRING("ETEN", tr(TextId::BtnFeed));
  setLanguage(Lang::EN);
  TEST_ASSERT_EQUAL_STRING("FEED", tr(TextId::BtnFeed));
}

void test_play_templates_in_both_languages(void) {
  char b[48];
  snprintf(b, sizeof(b), tr(TextId::PlayCaught), 7);
  TEST_ASSERT_EQUAL_STRING("7 gevangen! Goed gedaan!", b);
  snprintf(b, sizeof(b), tr(TextId::TrickFlip), "oreo");
  TEST_ASSERT_EQUAL_STRING("oreo kan nu een salto!", b);
  snprintf(b, sizeof(b), tr(TextId::TrickPeekaboo), "Mochi");
  TEST_ASSERT_EQUAL_STRING("Mochi kan nu kiekeboe spelen!", b);
  setLanguage(Lang::EN);
  snprintf(b, sizeof(b), tr(TextId::TrickJump), "Mochi");
  TEST_ASSERT_EQUAL_STRING("Mochi learned the big jump!", b);
  snprintf(b, sizeof(b), tr(TextId::PlayCaught), 7);
  TEST_ASSERT_EQUAL_STRING("7 caught! Well done!", b);
}

void test_empty_dutch_falls_back_to_english(void) {
  TEST_ASSERT_EQUAL_STRING("back", pickText(Lang::NL, "back", ""));
  TEST_ASSERT_EQUAL_STRING("back", pickText(Lang::NL, "back", nullptr));
  TEST_ASSERT_EQUAL_STRING("terug", pickText(Lang::NL, "back", "terug"));
}

// Decode one UTF-8 code point; returns its byte length, or 0 when malformed.
static unsigned utf8Next(const unsigned char* p, uint32_t& cp) {
  if (p[0] < 0x80) { cp = p[0]; return 1; }
  if ((p[0] & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
    cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
    return cp >= 0x80 ? 2 : 0;
  }
  if ((p[0] & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
    cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
    return cp >= 0x800 ? 3 : 0;
  }
  return 0;   // 4-byte sequences are never in the font range
}
static bool inFontRange(uint32_t cp) {
  for (const FontRange& r : FONT_RANGE_LIST) if (cp >= r.lo && cp <= r.hi) return true;
  return false;
}

// Every string is valid UTF-8 whose code points all sit in the converted Fredoka
// range (core/font_range.h): the guard that replaces LVGL's missing-glyph box.
void test_every_text_is_valid_utf8_in_font_range(void) {
  const Lang langs[] = {Lang::EN, Lang::NL};
  for (Lang l : langs) {
    setLanguage(l);
    for (unsigned i = 0; i < (unsigned)TextId::Count; i++) {
      const char* t = tr((TextId)i);
      TEST_ASSERT_NOT_NULL(t);
      TEST_ASSERT_TRUE(t[0] != '\0');
      for (const unsigned char* c = (const unsigned char*)t; *c;) {
        uint32_t cp = 0;
        const unsigned n = utf8Next(c, cp);
        TEST_ASSERT_TRUE_MESSAGE(n != 0, t);
        TEST_ASSERT_TRUE_MESSAGE(inFontRange(cp), t);
        c += n;
      }
    }
  }
}

int main(int, char**) {
  s_bootLang = language();
  UNITY_BEGIN();
  RUN_TEST(test_default_language_is_dutch);
  RUN_TEST(test_empty_dutch_falls_back_to_english);
  RUN_TEST(test_play_templates_in_both_languages);
  RUN_TEST(test_every_text_is_valid_utf8_in_font_range);
  return UNITY_END();
}
