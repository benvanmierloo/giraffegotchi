#include <unity.h>
#include <string.h>
#include "core/life.h"

using namespace life;

void setUp(void) {}
void tearDown(void) {}

static const int64_t DEC30_NOON = 1798632000;   // 2026-12-30 12:00 UTC

void test_stage_from_day(void) {
  TEST_ASSERT_EQUAL((int)Stage::Baby,  (int)stageForDay(1));
  TEST_ASSERT_EQUAL((int)Stage::Baby,  (int)stageForDay(2));
  TEST_ASSERT_EQUAL((int)Stage::Kid,   (int)stageForDay(3));
  TEST_ASSERT_EQUAL((int)Stage::Teen,  (int)stageForDay(5));
  TEST_ASSERT_EQUAL((int)Stage::Grown, (int)stageForDay(7));
  TEST_ASSERT_EQUAL((int)Stage::Grown, (int)stageForDay(30));
}

void test_day_counting_across_year(void) {
  TEST_ASSERT_EQUAL_UINT32(1, dayNumber(20261230, 20261230));
  TEST_ASSERT_EQUAL_UINT32(3, dayNumber(20261230, 20270101));   // 30 Dec -> 1 Jan
  TEST_ASSERT_EQUAL_UINT32(3, dayNumber(20240228, 20240301));   // leap year: 28 Feb -> 1 Mar
  TEST_ASSERT_EQUAL_UINT32(1, dayNumber(20261230, 20261229));   // clock behind the hatch date
  TEST_ASSERT_EQUAL_UINT32(20261230, ymdFromEpoch(DEC30_NOON, 0));
  TEST_ASSERT_EQUAL_UINT32(20261231, ymdFromEpoch(DEC30_NOON + 12 * 3600, 60));   // local UTC+1 past midnight
}

void test_stage_is_monotonic_and_clock_adopts(void) {
  LifeRec r; hatch(r, DEC30_NOON);
  strcpy(r.name, "Bao");
  TEST_ASSERT_FALSE(refresh(r, DEC30_NOON, 0));                              // day 1, still baby
  TEST_ASSERT_TRUE(refresh(r, DEC30_NOON + 2 * 86400, 0));                   // day 3 -> kid
  TEST_ASSERT_EQUAL((int)Stage::Kid, (int)r.stage);
  TEST_ASSERT_TRUE(partyPending(r));                                          // celebrated stays baby
  TEST_ASSERT_FALSE(refresh(r, DEC30_NOON - 5 * 86400, 0));                  // clock far behind: never lowers
  TEST_ASSERT_EQUAL((int)Stage::Kid, (int)r.stage);
  TEST_ASSERT_FALSE(refresh(r, 0, 0));                                        // clock lost: unchanged
  TEST_ASSERT_EQUAL((int)Stage::Kid, (int)r.stage);

  // Hatched offline: awakeMin counts, then a valid clock adopts without stepping back.
  LifeRec o; hatch(o, 0);
  TEST_ASSERT_EQUAL_UINT32(0, o.hatchEpoch);
  o.awakeMin = 3 * 1440;                                                      // powered on 3 days
  TEST_ASSERT_TRUE(refresh(o, 0, 0));                                         // fallback: day 4 -> kid
  TEST_ASSERT_EQUAL((int)Stage::Kid, (int)o.stage);
  TEST_ASSERT_FALSE(refresh(o, DEC30_NOON, 0));                              // adopts hatch = now - 3 d
  TEST_ASSERT_EQUAL_UINT32(DEC30_NOON - 3 * 86400, o.hatchEpoch);
  TEST_ASSERT_EQUAL_UINT32(4, currentDay(o, DEC30_NOON, 0));
}

void test_egg_cannot_hatch_faster_than_tap_cap(void) {
  LifeRec r; clear(r, Kind::Egg);
  uint32_t rem = 0; bool hatched = false; uint32_t ms = 0;
  while (!hatched && ms < 3600000u) {                         // tap on every 250 ms frame
    hatched = eggStep(r, rem, 250, 1);
    ms += 250;
  }
  TEST_ASSERT_TRUE(hatched);
  TEST_ASSERT_EQUAL_UINT8(EGG_TAP_CAP, r.tapPts);
  TEST_ASSERT_TRUE(ms >= 190000u && ms <= 215000u);           // ~3.3 min: 40 passive points x 5 s
  TEST_ASSERT_EQUAL_UINT8(3, crackLevel(r.warmth));

  LifeRec q; clear(q, Kind::Egg);                              // untouched: ~8.3 min
  rem = 0; ms = 0; hatched = false;
  while (!hatched) { hatched = eggStep(q, rem, 1000, 0); ms += 1000; }
  TEST_ASSERT_TRUE(ms >= 480000u && ms <= 520000u);

  LifeRec m; clear(m, Kind::Egg);                              // a burst of taps in one call is clamped
  rem = 0;
  eggStep(m, rem, 10, 50);
  TEST_ASSERT_TRUE(m.warmth <= 2 * EGG_TAP_PTS);
}

void test_style_tie_order_and_all_zero(void) {
  const uint16_t zero[4] = {0, 0, 0, 0};
  TEST_ASSERT_EQUAL((int)Style::Sparkly, (int)decideStyle(zero));
  const uint16_t tie[4] = {0, 40, 18, 0};                      // sporty and sleepyhead both score 256
  TEST_ASSERT_EQUAL((int)Style::Sporty, (int)decideStyle(tie));
  const uint16_t foodie[4] = {10, 10, 5, 18};
  TEST_ASSERT_EQUAL((int)Style::Foodie, (int)decideStyle(foodie));

  LifeRec r; hatch(r, DEC30_NOON);                             // grown-up freezes the style
  r.counters[1] = 30;
  refresh(r, DEC30_NOON + 6 * 86400, 0);
  TEST_ASSERT_EQUAL((int)Stage::Grown, (int)r.stage);
  TEST_ASSERT_EQUAL((int)Style::Sporty, (int)r.style);
  TEST_ASSERT_EQUAL_UINT8(GIFT_SWEATBAND, styleGift((Style)r.style));
}

void test_care_cap_and_rates(void) {
  LifeRec r; hatch(r, DEC30_NOON);
  CareCap cap; memset(&cap, 0, sizeof(cap));
  int counted = 0;
  for (int i = 0; i < 20; i++) counted += noteCare(r, cap, CareKind::Play, 1000u + i * 1000);
  TEST_ASSERT_EQUAL(CARE_CAP_PER_HOUR, counted);               // mashing counts 4 an hour
  TEST_ASSERT_TRUE(noteCare(r, cap, CareKind::Play, 1000u + 3600000u));
  TEST_ASSERT_EQUAL_UINT16(5, r.counters[1]);

  TEST_ASSERT_EQUAL_UINT16(384, needRateQ8(Stage::Baby));
  TEST_ASSERT_EQUAL_UINT16(256, needRateQ8(Stage::Grown));
  TEST_ASSERT_TRUE(schoolExempt(r, 5));                        // unnamed (naming pending): exempt
  strcpy(r.name, "Bao");
  TEST_ASSERT_TRUE(schoolExempt(r, 1));                        // day-1 baby stays home
  TEST_ASSERT_FALSE(schoolExempt(r, 2));
}

void test_sanitize_cuts_broken_name(void) {
  LifeRec r; clear(r, Kind::Hatched);
  r.stage = 9; r.celebrated = 9; r.warmth = 200;
  memcpy(r.name, "Lo\xC3\xAF" "c\xC3", 7);                     // "Loïc" + half an accent
  sanitize(r);
  TEST_ASSERT_EQUAL((int)Stage::Grown, (int)r.stage);
  TEST_ASSERT_EQUAL_STRING("Lo\xC3\xAF" "c", r.name);
}

void test_gifts_for_skipped_stages(void) {
  TEST_ASSERT_EQUAL_UINT8(GIFT_BOW, giftsEarned((uint8_t)Stage::Baby, (uint8_t)Stage::Kid, 0));
  // teen -> grown with a sporty style: only the sweatband is new
  TEST_ASSERT_EQUAL_UINT8(GIFT_SWEATBAND, giftsEarned((uint8_t)Stage::Teen, (uint8_t)Stage::Grown, (uint8_t)Style::Sporty));
  // baby -> teen in one go (a skip): bow and star clip, both bits
  TEST_ASSERT_EQUAL_UINT8(GIFT_BOW | GIFT_STAR, giftsEarned((uint8_t)Stage::Baby, (uint8_t)Stage::Teen, 0));
  TEST_ASSERT_EQUAL_UINT8(0, giftsEarned((uint8_t)Stage::Kid, (uint8_t)Stage::Kid, 0));
  TEST_ASSERT_EQUAL_UINT8(GIFT_STAR, wornGift(GIFT_BOW | GIFT_STAR));
  TEST_ASSERT_EQUAL_UINT8(GIFT_TIARA, wornGift(GIFT_BOW | GIFT_STAR | GIFT_TIARA));
  TEST_ASSERT_EQUAL_UINT8(0, wornGift(0));
}

void test_name_letters_utf8(void) {
  char b[NAME_BYTES];
  // typing "chloe-diaeresis" one key at a time normalises to "Chloë"
  b[0] = 0;
  TEST_ASSERT_TRUE(nameAppend(b, "c"));
  TEST_ASSERT_TRUE(nameAppend(b, "H"));
  TEST_ASSERT_TRUE(nameAppend(b, "L"));
  TEST_ASSERT_TRUE(nameAppend(b, "o"));
  TEST_ASSERT_TRUE(nameAppend(b, "\xC3\xAB"));
  TEST_ASSERT_EQUAL_STRING("Chlo\xC3\xAB", b);
  TEST_ASSERT_EQUAL_INT(5, nameLetters(b));
  nameBackspace(b);
  TEST_ASSERT_EQUAL_STRING("Chlo", b);
  // 8 letters, 3 of them accented: accepted whole (16 bytes, so the limit counts letters, not bytes)
  b[0] = 0;
  const char* keys[] = {"l", "o", "\xC3\xAF", "c", "\xC3\xA9", "\xC3\xA8", "a", "n"};
  for (const char* k : keys) TEST_ASSERT_TRUE(nameAppend(b, k));
  TEST_ASSERT_EQUAL_INT(8, nameLetters(b));
  TEST_ASSERT_EQUAL_STRING("Lo\xC3\xAF" "c\xC3\xA9\xC3\xA8" "an", b);
  TEST_ASSERT_FALSE(nameAppend(b, "x"));              // a 9th letter is refused
  TEST_ASSERT_EQUAL_INT(8, nameLetters(b));
  // 8 two-byte letters fill NAME_BYTES exactly (16 + NUL)
  b[0] = 0;
  for (int i = 0; i < 8; i++) TEST_ASSERT_TRUE(nameAppend(b, "\xC3\xA7"));
  TEST_ASSERT_EQUAL_INT(16, (int)strlen(b));
  TEST_ASSERT_FALSE(nameAppend(b, "\xC3\xA7"));
  // rejects: digits, punctuation, unlisted accents, multi-letter keys
  b[0] = 0;
  TEST_ASSERT_FALSE(nameAppend(b, "1"));
  TEST_ASSERT_FALSE(nameAppend(b, " "));
  TEST_ASSERT_FALSE(nameAppend(b, "\xC3\xB1"));      // n-tilde is not on the list
  TEST_ASSERT_FALSE(nameAppend(b, "ab"));
  TEST_ASSERT_EQUAL_STRING("", b);
  nameBackspace(b);                                    // no-op when empty
  TEST_ASSERT_EQUAL_STRING("", b);
}

void test_name_from_normalises_and_bounds(void) {
  char b[NAME_BYTES];
  nameFrom(b, "MOCHI");
  TEST_ASSERT_EQUAL_STRING("Mochi", b);
  nameFrom(b, "\xC3\xA9lo\xC3\xAFse");                // e-acute first: capital E-acute
  TEST_ASSERT_EQUAL_STRING("\xC3\x89lo\xC3\xAFse", b);
  nameFrom(b, "A1 b-c!");                              // non-letters skipped
  TEST_ASSERT_EQUAL_STRING("Abc", b);
  nameFrom(b, "abcdefghijkl");                         // cut at 8 letters
  TEST_ASSERT_EQUAL_STRING("Abcdefgh", b);
  nameFrom(b, nullptr);
  TEST_ASSERT_EQUAL_STRING("", b);
  nameFrom(b, "\xC3");                                // a truncated multibyte tail is dropped
  TEST_ASSERT_EQUAL_STRING("", b);
  LifeRec r;
  clear(r, Kind::Hatched);
  setName(r, "fran\xC3\xA7ois!");
  TEST_ASSERT_EQUAL_STRING("Fran\xC3\xA7ois", r.name);
  TEST_ASSERT_TRUE(named(r));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_stage_from_day);
  RUN_TEST(test_day_counting_across_year);
  RUN_TEST(test_stage_is_monotonic_and_clock_adopts);
  RUN_TEST(test_egg_cannot_hatch_faster_than_tap_cap);
  RUN_TEST(test_style_tie_order_and_all_zero);
  RUN_TEST(test_care_cap_and_rates);
  RUN_TEST(test_sanitize_cuts_broken_name);
  RUN_TEST(test_gifts_for_skipped_stages);
  RUN_TEST(test_name_letters_utf8);
  RUN_TEST(test_name_from_normalises_and_bounds);
  return UNITY_END();
}
