#include <unity.h>
#include "core/text.h"

static Lang s_bootLang;   // language() before any test touched it = the compiled default

void setUp(void) { setLanguage(Lang::NL); }
void tearDown(void) {}

void test_default_language_is_dutch(void) {
  TEST_ASSERT_EQUAL(int(Lang::NL), int(s_bootLang));
  TEST_ASSERT_EQUAL_STRING("ETEN", tr(TextId::BtnFeed));
  setLanguage(Lang::EN);
  TEST_ASSERT_EQUAL_STRING("FEED", tr(TextId::BtnFeed));
}

void test_empty_dutch_falls_back_to_english(void) {
  TEST_ASSERT_EQUAL_STRING("back", pickText(Lang::NL, "back", ""));
  TEST_ASSERT_EQUAL_STRING("back", pickText(Lang::NL, "back", nullptr));
  TEST_ASSERT_EQUAL_STRING("terug", pickText(Lang::NL, "back", "terug"));
}

void test_every_text_is_printable_ascii(void) {
  const Lang langs[] = {Lang::EN, Lang::NL};
  for (Lang l : langs) {
    setLanguage(l);
    for (unsigned i = 0; i < (unsigned)TextId::Count; i++) {
      const char* t = tr((TextId)i);
      TEST_ASSERT_NOT_NULL(t);
      TEST_ASSERT_TRUE(t[0] != '\0');
      for (const char* c = t; *c; c++) TEST_ASSERT_TRUE((unsigned char)*c >= 0x20 && (unsigned char)*c < 0x80);
    }
  }
}

int main(int, char**) {
  s_bootLang = language();
  UNITY_BEGIN();
  RUN_TEST(test_default_language_is_dutch);
  RUN_TEST(test_empty_dutch_falls_back_to_english);
  RUN_TEST(test_every_text_is_printable_ascii);
  return UNITY_END();
}
