#include <unity.h>
#include "core/setup_rules.h"

void setUp(void) {}
void tearDown(void) {}

void test_dutch_name_accepted(void) {
  char out[25];
  TEST_ASSERT_TRUE(setup_rules::cleanName("  Zo\xC3\xAB ", out, sizeof(out)));   // "Zoë", trimmed
  TEST_ASSERT_EQUAL_STRING("Zo\xC3\xAB", out);
}

void test_emoji_and_long_names_refused(void) {
  TEST_ASSERT_FALSE(setup_rules::validName("Zo\xF0\x9F\x98\x80"));   // Zo + U+1F600
  TEST_ASSERT_FALSE(setup_rules::validName("Abcdefghijklm"));        // 13 letters
  TEST_ASSERT_TRUE(setup_rules::validName("Abcdefghijkl"));          // 12 letters
}

void test_impossible_date_refused(void) {
  TEST_ASSERT_FALSE(setup_rules::validDate(2017, 2, 31));
  TEST_ASSERT_TRUE(setup_rules::validDate(2016, 2, 29));
}

void test_school_end_before_start_uses_defaults(void) {
  setup_rules::SetupValues v = setup_rules::emptyValues();
  v.schoolStartMin = 15 * 60;
  v.schoolEndMin = 8 * 60;
  const care::Schedule s = setup_rules::schedule(v), d = care::defaultSchedule();
  TEST_ASSERT_EQUAL_UINT16(d.schoolStartMin, s.schoolStartMin);
  TEST_ASSERT_EQUAL_UINT16(d.schoolEndMin, s.schoolEndMin);
}

void test_christmas_break_across_new_year(void) {
  setup_rules::SetupValues v = setup_rules::emptyValues();
  v.breaks[0] = {20251220, 20260104};
  const care::Schedule s = setup_rules::schedule(v);
  TEST_ASSERT_FALSE(care::inSchool(s, 20260101, 4, 10 * 60));   // Thu 1 Jan 2026 10:00: holiday
  TEST_ASSERT_TRUE(care::inSchool(s, 20260105, 1, 10 * 60));    // Mon 5 Jan 2026 10:00: school
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_dutch_name_accepted);
  RUN_TEST(test_emoji_and_long_names_refused);
  RUN_TEST(test_impossible_date_refused);
  RUN_TEST(test_school_end_before_start_uses_defaults);
  RUN_TEST(test_christmas_break_across_new_year);
  return UNITY_END();
}
