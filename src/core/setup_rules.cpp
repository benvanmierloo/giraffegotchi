#include "setup_rules.h"
#include <string.h>

namespace setup_rules {

SetupValues emptyValues() {
  SetupValues v;
  memset(&v, 0, sizeof(v));
  v.lat100 = BRUSSELS_LAT100;
  v.lon100 = BRUSSELS_LON100;
  v.schoolDays = UNSET_DAYS;
  v.schoolStartMin = v.schoolEndMin = v.bedMin = v.wakeMin = UNSET_MIN;
  return v;
}

namespace {
bool nameAscii(unsigned char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' ' || c == '-' || c == '\'';
}
}  // namespace

bool cleanName(const char* in, char* out, size_t outSize) {
  if (!in || !out || outSize == 0) return false;
  out[0] = 0;
  while (*in == ' ') in++;                                 // trim leading spaces
  char buf[64];                                            // trimmed copy, checked against outSize at the end
  size_t o = 0;
  int cps = 0;
  const unsigned char* p = (const unsigned char*)in;
  while (*p) {
    const unsigned char c = p[0];
    char enc[3];
    size_t n;
    if (c < 0x80) {
      if (!nameAscii(c)) return false;
      enc[0] = (char)c; n = 1; p += 1;
    } else if (c == 0xC3 && (p[1] & 0xC0) == 0x80) {       // U+00C0..U+00FF
      const unsigned cp = 0xC0 | (p[1] & 0x3F);
      if (cp == 0xD7 || cp == 0xF7) return false;          // × and ÷
      enc[0] = (char)p[0]; enc[1] = (char)p[1]; n = 2; p += 2;
    } else if (c == 0xE2 && p[1] == 0x80 && p[2] == 0x99) {  // U+2019 (phones' smart apostrophe)
      enc[0] = '\''; n = 1; p += 3;
    } else {
      return false;                                        // anything else (emoji, other scripts, bad UTF-8)
    }
    if (o + n >= sizeof(buf)) return false;                // runaway input
    memcpy(buf + o, enc, n);
    o += n;
    cps++;
  }
  while (o > 0 && buf[o - 1] == ' ') { o--; cps--; }       // trim trailing spaces
  if (cps < 1 || cps > NAME_MAX_CP || o >= outSize) return false;
  memcpy(out, buf, o);
  out[o] = 0;
  return true;
}

bool validName(const char* utf8) {
  char tmp[sizeof(SetupValues::childName)];
  return cleanName(utf8, tmp, sizeof(tmp));
}

bool validDate(int y, int m, int d) {
  if (y < 1900 || y > 2100 || m < 1 || m > 12 || d < 1) return false;
  static const int DIM[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
  return d <= DIM[m - 1] + (m == 2 && leap ? 1 : 0);
}

bool validYmd(uint32_t ymd) { return validDate((int)(ymd / 10000), (int)(ymd / 100 % 100), (int)(ymd % 100)); }

care::Schedule schedule(const SetupValues& v) {
  care::Schedule s = care::defaultSchedule();
  if (v.schoolDays != UNSET_DAYS) s.schoolDays = v.schoolDays & 0x7F;
  const uint16_t start = v.schoolStartMin != UNSET_MIN ? v.schoolStartMin : s.schoolStartMin;
  const uint16_t end   = v.schoolEndMin   != UNSET_MIN ? v.schoolEndMin   : s.schoolEndMin;
  if (start < end && end <= 1440) { s.schoolStartMin = start; s.schoolEndMin = end; }   // else both default
  const uint16_t bed  = v.bedMin  != UNSET_MIN ? v.bedMin  : s.bedtimeMin;
  const uint16_t wake = v.wakeMin != UNSET_MIN ? v.wakeMin : s.wakeMin;
  if (bed < 1440 && wake < 1440 && bed != wake) { s.bedtimeMin = bed; s.wakeMin = wake; }
  if (v.birthMonth && validDate(v.birthYear ? v.birthYear : 2000, v.birthMonth, v.birthDay)) {
    s.birthdayMonth = v.birthMonth;
    s.birthdayDay = v.birthDay;
  }
  int n = 0;
  for (int i = 0; i < MAX_BREAKS; i++) {
    const care::DateRange r = v.breaks[i];
    if (r.from && validYmd(r.from) && validYmd(r.to) && r.from <= r.to) s.breaks[n++] = r;
  }
  return s;
}

const char* greetingName(const SetupValues& v) { return validName(v.childName) ? v.childName : ""; }

}  // namespace setup_rules
