#include <unity.h>
#include "rig/expression.h"

// The pure emotion -> expression table (pet-parts-rig D6).

void setUp(void) {}
void tearDown(void) {}

static const int EMOTIONS = (int)Emotion::Grumpy + 1;   // Grumpy is the last Emotion

static RoleMask baseRoles() {
  RoleMask m = 0;
  for (int r = R_BODY; r <= R_MOUTH_OPEN; r++) m |= roleBit(r);
  return m;
}

static void assertPresent(const Expression& x, RoleMask m) {
  if (x.eyeL >= 0) TEST_ASSERT_TRUE(m & roleBit(x.eyeL));
  if (x.eyeR >= 0) TEST_ASSERT_TRUE(m & roleBit(x.eyeR));
  TEST_ASSERT_TRUE(x.mouth >= 0 && (m & roleBit(x.mouth)));
  for (int i = 0; i < EXPR_MAX_EXTRAS; i++)
    if (x.extras[i] >= 0) TEST_ASSERT_TRUE(m & roleBit(x.extras[i]));
}

// Every emotion maps only to roles the part set has: all roles, then base only.
void test_every_emotion_uses_present_roles(void) {
  const RoleMask all = (roleBit(R_COUNT) - 1);
  for (int e = 0; e < EMOTIONS; e++) {
    assertPresent(expressionFor((Emotion)e, all), all);
    assertPresent(expressionFor((Emotion)e, baseRoles()), baseRoles());
  }
}

// With only the base parts, Sad falls back to the open pupils and the smile.
void test_sad_falls_back_with_base_parts(void) {
  const Expression x = expressionFor(Emotion::Sad, baseRoles());
  TEST_ASSERT_EQUAL_INT(-1, x.eyeL);
  TEST_ASSERT_EQUAL_INT(-1, x.eyeR);
  TEST_ASSERT_EQUAL_INT(R_MOUTH_SMILE, x.mouth);
  TEST_ASSERT_EQUAL_INT(-1, x.extras[0]);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_emotion_uses_present_roles);
  RUN_TEST(test_sad_falls_back_with_base_parts);
  return UNITY_END();
}
