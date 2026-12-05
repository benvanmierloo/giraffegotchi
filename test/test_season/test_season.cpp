#include <unity.h>
#include "core/season.h"

using namespace season;

void setUp() {}
void tearDown() {}

void test_winter_ends_jan31_hearts_start_feb1() {
  TEST_ASSERT_EQUAL((int)Ambient::Snow, (int)decorFor(1, 31, 0, 0).ambient);
  TEST_ASSERT_EQUAL((int)Ambient::Hearts, (int)decorFor(2, 1, 0, 0).ambient);
}
void test_snow_resumes_feb15() {
  TEST_ASSERT_EQUAL((int)Ambient::Hearts, (int)decorFor(2, 14, 0, 0).ambient);
  TEST_ASSERT_EQUAL((int)Ambient::Snow, (int)decorFor(2, 15, 0, 0).ambient);
}
void test_pumpkin_from_oct24() {
  TEST_ASSERT_EQUAL((int)Special::None, (int)decorFor(10, 23, 0, 0).special);
  const DateDecor d = decorFor(10, 24, 0, 0);
  TEST_ASSERT_EQUAL((int)Special::Pumpkin, (int)d.special);
  TEST_ASSERT_EQUAL((int)Ambient::Leaves, (int)d.ambient);   // the season continues under it
  TEST_ASSERT_FALSE(d.greet);
}
void test_birthday_on_christmas_beats_lights_snow_stays() {
  const DateDecor d = decorFor(12, 25, 12, 25);
  TEST_ASSERT_EQUAL((int)Special::Birthday, (int)d.special);
  TEST_ASSERT_EQUAL((int)Ambient::Snow, (int)d.ambient);
  TEST_ASSERT_TRUE(d.greet);
  TEST_ASSERT_EQUAL((int)Special::Lights, (int)decorFor(12, 25, 3, 14).special);
}
void test_no_birthday_configured() {
  const DateDecor d = decorFor(3, 14, 0, 0);
  TEST_ASSERT_EQUAL((int)Special::None, (int)d.special);
  TEST_ASSERT_FALSE(d.greet);
  TEST_ASSERT_EQUAL((int)Ambient::Petals, (int)d.ambient);
}
void test_new_year_without_birthday_is_not_a_birthday() {
  const DateDecor d = decorFor(1, 1, 0, 0);          // no birthday configured: 1 Jan is New Year only
  TEST_ASSERT_TRUE(d.special != Special::Birthday);
}
void test_summer_none_new_year_greets() {
  const DateDecor s = decorFor(7, 4, 0, 0);
  TEST_ASSERT_EQUAL((int)Ambient::None, (int)s.ambient);
  TEST_ASSERT_EQUAL((int)Special::None, (int)s.special);
  const DateDecor n = decorFor(1, 1, 0, 0);
  TEST_ASSERT_EQUAL((int)Special::NewYear, (int)n.special);
  TEST_ASSERT_TRUE(n.greet);
  TEST_ASSERT_EQUAL((int)Special::Birthday, (int)decorFor(1, 1, 1, 1).special);
}
void test_unknown_date_is_nothing() {
  const DateDecor d = decorFor(0, 0, 1, 1);
  TEST_ASSERT_EQUAL((int)Ambient::None, (int)d.ambient);
  TEST_ASSERT_EQUAL((int)Special::None, (int)d.special);
  TEST_ASSERT_FALSE(d.greet);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_winter_ends_jan31_hearts_start_feb1);
  RUN_TEST(test_snow_resumes_feb15);
  RUN_TEST(test_pumpkin_from_oct24);
  RUN_TEST(test_birthday_on_christmas_beats_lights_snow_stays);
  RUN_TEST(test_no_birthday_configured);
  RUN_TEST(test_new_year_without_birthday_is_not_a_birthday);
  RUN_TEST(test_summer_none_new_year_greets);
  RUN_TEST(test_unknown_date_is_nothing);
  return UNITY_END();
}
