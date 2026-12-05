#include <unity.h>
#include <string.h>
#include "core/setup_rules.h"

void setUp(void) {}
void tearDown(void) {}

void test_dutch_name_accepted(void) {
  char out[25];
  TEST_ASSERT_TRUE(setup_rules::cleanName("  Chlo\xC3\xAB ", out, sizeof(out)));   // "Chloë", trimmed
  TEST_ASSERT_EQUAL_STRING("Chlo\xC3\xAB", out);
}

void test_emoji_and_long_names_refused(void) {
  TEST_ASSERT_FALSE(setup_rules::validName("Chlo\xF0\x9F\x98\x80"));   // Zo + U+1F600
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

void test_no_stored_birthday_means_none(void) {
  uint8_t m = 9, d = 9;
  TEST_ASSERT_FALSE(setup_rules::birthday(setup_rules::emptyValues(), m, d));   // never a 1 Jan placeholder
  TEST_ASSERT_EQUAL_UINT8(0, m);
  TEST_ASSERT_EQUAL_UINT8(0, d);
  TEST_ASSERT_EQUAL_UINT8(0, setup_rules::schedule(setup_rules::emptyValues()).birthdayMonth);
  TEST_ASSERT_EQUAL_UINT8(0, care::defaultSchedule().birthdayMonth);
  setup_rules::SetupValues v = setup_rules::emptyValues();
  v.birthYear = 2015; v.birthMonth = 6; v.birthDay = 21;                          // stored (setup page / SEED_BIRTHDAY)
  TEST_ASSERT_TRUE(setup_rules::birthday(v, m, d));
  TEST_ASSERT_EQUAL_UINT8(6, m);
  TEST_ASSERT_EQUAL_UINT8(21, d);
  v.birthMonth = 2; v.birthDay = 31;                                              // not a real date: none
  TEST_ASSERT_FALSE(setup_rules::birthday(v, m, d));
  TEST_ASSERT_EQUAL_UINT8(0, m);
}

void test_christmas_break_across_new_year(void) {
  setup_rules::SetupValues v = setup_rules::emptyValues();
  v.breaks[0] = {20251220, 20260104};
  const care::Schedule s = setup_rules::schedule(v);
  TEST_ASSERT_FALSE(care::inSchool(s, 20260101, 4, 10 * 60));   // Thu 1 Jan 2026 10:00: holiday
  TEST_ASSERT_TRUE(care::inSchool(s, 20260105, 1, 10 * 60));    // Mon 5 Jan 2026 10:00: school
}

void test_posix_tz_syntax(void) {
  TEST_ASSERT_TRUE(setup_rules::validPosixTz("XST-1XDT,M3.5.0/2,M10.5.0/3"));   // derived Brussels
  TEST_ASSERT_TRUE(setup_rules::validPosixTz(setup_rules::BRUSSELS_TZ));
  TEST_ASSERT_TRUE(setup_rules::validPosixTz("XST-5:30"));                      // fixed offset
  TEST_ASSERT_FALSE(setup_rules::validPosixTz("CET-1CEST"));                    // DST name without rules
  TEST_ASSERT_FALSE(setup_rules::validPosixTz("Europe/Brussels"));
}

void test_sky_city_lookup(void) {
  int16_t lat, lon;
  TEST_ASSERT_TRUE(setup_rules::skyCity("Europe/Amsterdam", lat, lon));
  TEST_ASSERT_EQUAL_INT16(5237, lat);
  TEST_ASSERT_FALSE(setup_rules::skyCity("America/Chicago", lat, lon));         // -> Brussels
  TEST_ASSERT_EQUAL_INT16(setup_rules::BRUSSELS_LAT100, lat);
  TEST_ASSERT_EQUAL_INT16(setup_rules::BRUSSELS_LON100, lon);
}

struct Kv { const char* k; const char* v; };
static const char* kvGet(void* ctx, const char* key) {
  for (const Kv* p = (const Kv*)ctx; p->k; p++) if (strcmp(p->k, key) == 0) return p->v;
  return nullptr;
}

void test_save_form_errors_and_unchanged_password(void) {
  setup_rules::SetupValues cur = setup_rules::emptyValues();
  strcpy(cur.ssid, "home");
  strcpy(cur.pass, "secret123");
  const Kv bad[] = {{"name", "Chlo\xF0\x9F\x98\x80"}, {"birth", "2015-02-31"}, {"ssid", "home"}, {"tz", "XST-1XDT,M3.5.0/2,M10.5.0/3"}, {nullptr, nullptr}};
  setup_rules::FormResult r = setup_rules::parseForm({kvGet, (void*)bad}, cur, true);
  TEST_ASSERT_FALSE(r.ok);
  TEST_ASSERT_EQUAL_STRING("letters", r.err[setup_rules::F_NAME]);
  TEST_ASSERT_EQUAL_STRING("date", r.err[setup_rules::F_BIRTH]);
  const Kv good[] = {{"name", "Chlo\xC3\xAB"}, {"birth", "2015-06-21"}, {"ssid", "home"}, {"pass", ""}, {"tz", "XST-1XDT,M3.5.0/2,M10.5.0/3"}, {"tzIana", "Europe/Brussels"}, {"holiday", "1"}, {nullptr, nullptr}};
  r = setup_rules::parseForm({kvGet, (void*)good}, cur, true);
  TEST_ASSERT_TRUE(r.ok);
  TEST_ASSERT_EQUAL_STRING("secret123", r.v.pass);                               // empty = unchanged
  TEST_ASSERT_FALSE(r.netChanged);
  TEST_ASSERT_TRUE(r.holiday);
  TEST_ASSERT_EQUAL_UINT8(6, r.v.birthMonth);
  TEST_ASSERT_EQUAL_UINT16(setup_rules::UNSET_MIN, r.v.bedMin);                 // no schedule sent: kept unset
}

// D13: a short press does nothing, 4 s opens settings on release, 10 s opens the erase screen at once.
void test_boot_button_hold(void) {
  using setup_rules::BootAct;
  setup_rules::BootHold h;
  TEST_ASSERT_EQUAL(int(BootAct::None), int(setup_rules::bootHoldStep(h, true, 1000)));
  TEST_ASSERT_EQUAL(int(BootAct::None), int(setup_rules::bootHoldStep(h, false, 3500)));    // 2.5 s: nothing
  setup_rules::bootHoldStep(h, true, 10000);
  TEST_ASSERT_EQUAL(int(BootAct::Hint), int(setup_rules::bootHoldStep(h, true, 13000)));
  TEST_ASSERT_EQUAL(int(BootAct::None), int(setup_rules::bootHoldStep(h, true, 13050)));     // hint only once
  TEST_ASSERT_EQUAL(int(BootAct::Settings), int(setup_rules::bootHoldStep(h, false, 14000)));
  setup_rules::bootHoldStep(h, true, 20000);
  setup_rules::bootHoldStep(h, true, 23000);
  TEST_ASSERT_EQUAL(int(BootAct::Erase), int(setup_rules::bootHoldStep(h, true, 30000)));
  TEST_ASSERT_EQUAL(int(BootAct::None), int(setup_rules::bootHoldStep(h, false, 31000)));   // no settings after erase
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_dutch_name_accepted);
  RUN_TEST(test_emoji_and_long_names_refused);
  RUN_TEST(test_impossible_date_refused);
  RUN_TEST(test_school_end_before_start_uses_defaults);
  RUN_TEST(test_christmas_break_across_new_year);
  RUN_TEST(test_posix_tz_syntax);
  RUN_TEST(test_sky_city_lookup);
  RUN_TEST(test_save_form_errors_and_unchanged_password);
  RUN_TEST(test_boot_button_hold);
  RUN_TEST(test_no_stored_birthday_means_none);
  return UNITY_END();
}
