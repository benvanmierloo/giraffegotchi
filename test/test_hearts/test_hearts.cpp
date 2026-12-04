#include <unity.h>
#include "core/hearts.h"

void setUp(void) {}
void tearDown(void) {}

void test_hearts_boundaries(void) {
  TEST_ASSERT_EQUAL_UINT8(0, heartsFor(0));
  TEST_ASSERT_EQUAL_UINT8(1, heartsFor(1));
  TEST_ASSERT_EQUAL_UINT8(1, heartsFor(25));
  TEST_ASSERT_EQUAL_UINT8(2, heartsFor(26));
  TEST_ASSERT_EQUAL_UINT8(4, heartsFor(100));
}

void test_hearts_clamped(void) {
  TEST_ASSERT_EQUAL_UINT8(4, heartsFor(101));
  TEST_ASSERT_EQUAL_UINT8(4, heartsFor(255));
  TEST_ASSERT_EQUAL_UINT8(0, heartsFor(-5));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_hearts_boundaries);
  RUN_TEST(test_hearts_clamped);
  return UNITY_END();
}
