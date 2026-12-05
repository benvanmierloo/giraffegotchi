#include "setup_rules.h"
#include <stdlib.h>
#include <string.h>
#include "../setup/sky_cities.h"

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

const char* nameError(const char* utf8) {
  char tmp[sizeof(SetupValues::childName)];
  if (cleanName(utf8, tmp, sizeof(tmp))) return nullptr;
  const char* p = utf8 ? utf8 : "";
  while (*p == ' ') p++;
  if (!*p) return "required";
  char big[64];                                            // same letters, no length limit: only the length is wrong?
  int cps = 0;
  for (const unsigned char* q = (const unsigned char*)p; *q; q++) if ((*q & 0xC0) != 0x80) cps++;
  if (cps > NAME_MAX_CP && strlen(p) < sizeof(big)) {
    // Re-check the first NAME_MAX_CP code points: if they pass, the name is just too long.
    size_t o = 0; int n = 0;
    for (const unsigned char* q = (const unsigned char*)p; *q && o + 1 < sizeof(big); q++) {
      if ((*q & 0xC0) != 0x80 && ++n > NAME_MAX_CP) break;
      big[o++] = (char)*q;
    }
    big[o] = 0;
    if (cleanName(big, tmp, sizeof(tmp))) return "length";
  }
  return "letters";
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

bool birthday(const SetupValues& v, uint8_t& month, uint8_t& day) {
  const care::Schedule s = schedule(v);   // the stored date when valid, else the compiled default
  month = s.birthdayMonth;
  day = s.birthdayDay;
  if (month >= 1 && month <= 12 && validDate(2000, month, day)) return true;   // (2000: 29 Feb counts)
  month = day = 0;
  return false;
}

const char* greetingName(const SetupValues& v) { return validName(v.childName) ? v.childName : ""; }

namespace {
bool isAlpha(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
bool isDigit(char c) { return c >= '0' && c <= '9'; }

bool tzName(const char*& p) {                            // >= 3 letters, or <...> (letters, digits, +, -)
  if (*p == '<') {
    const char* q = p + 1;
    int n = 0;
    while (*q && *q != '>') { if (!isAlpha(*q) && !isDigit(*q) && *q != '+' && *q != '-') return false; q++; n++; }
    if (*q != '>' || n < 3) return false;
    p = q + 1;
    return true;
  }
  int n = 0;
  while (isAlpha(*p)) { p++; n++; }
  return n >= 3;
}

bool tzNum(const char*& p, int maxV) {                   // 1-3 digits, <= maxV
  if (!isDigit(*p)) return false;
  int v = 0, n = 0;
  while (isDigit(*p) && n < 3) { v = v * 10 + (*p - '0'); p++; n++; }
  return !isDigit(*p) && v <= maxV;
}

bool tzTime(const char*& p, int maxH) {                  // [+-]h[:mm[:ss]]
  if (*p == '+' || *p == '-') p++;
  if (!tzNum(p, maxH)) return false;
  for (int i = 0; i < 2 && *p == ':'; i++) { p++; if (!tzNum(p, 59)) return false; }
  return true;
}

bool tzRule(const char*& p) {                            // ,Mm.w.d[/time]
  if (*p++ != ',' || *p++ != 'M') return false;
  if (!tzNum(p, 12) || *p++ != '.' || !tzNum(p, 5) || *p++ != '.' || !tzNum(p, 6)) return false;
  if (*p == '/') { p++; if (!tzTime(p, 167)) return false; }
  return true;
}

const char* get(const Form& f, const char* key) { return f.get ? f.get(f.ctx, key) : nullptr; }

bool parseYmd(const char* s, uint32_t& ymd) {           // "YYYY-MM-DD"
  if (!s || strlen(s) != 10 || s[4] != '-' || s[7] != '-') return false;
  static const int DIGITS[] = {0, 1, 2, 3, 5, 6, 8, 9};
  for (int i : DIGITS) if (!isDigit(s[i])) return false;
  const int y = atoi(s), m = atoi(s + 5), d = atoi(s + 8);
  if (!validDate(y, m, d)) return false;
  ymd = (uint32_t)(y * 10000 + m * 100 + d);
  return true;
}

uint16_t parseHm(const char* s) {                        // "HH:MM" -> minutes, else UNSET_MIN
  if (!s || strlen(s) != 5 || s[2] != ':' || !isDigit(s[0]) || !isDigit(s[1]) || !isDigit(s[3]) || !isDigit(s[4]))
    return UNSET_MIN;
  const int h = (s[0] - '0') * 10 + (s[1] - '0'), m = (s[3] - '0') * 10 + (s[4] - '0');
  return (h < 24 && m < 60) ? (uint16_t)(h * 60 + m) : UNSET_MIN;
}
}  // namespace

bool validPosixTz(const char* rule) {
  if (!rule) return false;
  const size_t len = strlen(rule);
  if (len < 4 || len >= sizeof(SetupValues::tzPosix)) return false;
  const char* p = rule;
  if (!tzName(p) || !tzTime(p, 24)) return false;
  if (!*p) return true;                                  // fixed offset, no summer time
  if (!tzName(p)) return false;
  if (*p && *p != ',' && !tzTime(p, 24)) return false;
  return tzRule(p) && tzRule(p) && !*p;
}

bool skyCity(const char* iana, int16_t& lat100, int16_t& lon100) {
  if (iana && iana[0])
    for (int i = 0; i < SKY_CITY_COUNT; i++)
      if (strcmp(iana, SKY_CITIES[i].iana) == 0) { lat100 = SKY_CITIES[i].lat100; lon100 = SKY_CITIES[i].lon100; return true; }
  lat100 = BRUSSELS_LAT100;
  lon100 = BRUSSELS_LON100;
  return false;
}

const char* const FIELD_KEYS[FIELD_COUNT] = {"name", "birth", "ssid", "pass", "tz"};

FormResult parseForm(const Form& f, const SetupValues& cur, bool netSecured) {
  FormResult r;
  memset(&r, 0, sizeof(r));
  r.v = cur;
  SetupValues& v = r.v;

  const char* lang = get(f, "lang");
  v.lang = (lang && strcmp(lang, "en") == 0) ? 1 : 0;

  const char* name = get(f, "name");
  if ((r.err[F_NAME] = nameError(name)) == nullptr) cleanName(name, v.childName, sizeof(v.childName));

  uint32_t birth = 0;
  if (!parseYmd(get(f, "birth"), birth)) r.err[F_BIRTH] = get(f, "birth") && *get(f, "birth") ? "date" : "required";
  else { v.birthYear = (uint16_t)(birth / 10000); v.birthMonth = (uint8_t)(birth / 100 % 100); v.birthDay = (uint8_t)(birth % 100); }

  const char* ssid = get(f, "ssid");
  const size_t ssidLen = ssid ? strlen(ssid) : 0;
  if (ssidLen == 0) r.err[F_SSID] = "required";
  else if (ssidLen >= sizeof(v.ssid)) r.err[F_SSID] = "length";
  else {
    const bool sameNet = strcmp(ssid, cur.ssid) == 0;
    strlcpy(v.ssid, ssid, sizeof(v.ssid));
    const char* pass = get(f, "pass");
    const size_t passLen = pass ? strlen(pass) : 0;
    if (passLen == 0) {
      if (sameNet && cur.pass[0]) strlcpy(v.pass, cur.pass, sizeof(v.pass));   // "unchanged"
      else if (netSecured) r.err[F_PASS] = "pass";
      else v.pass[0] = 0;                                                       // open network
    } else if (passLen < 8 || passLen > 63) {
      r.err[F_PASS] = "passlen";                                                // WPA2: 8..63 characters
    } else {
      strlcpy(v.pass, pass, sizeof(v.pass));
    }
  }

  const char* tz = get(f, "tz");
  if (!tz || !*tz) strlcpy(v.tzPosix, BRUSSELS_TZ, sizeof(v.tzPosix));
  else if (!validPosixTz(tz)) r.err[F_TZ] = "rule";
  else strlcpy(v.tzPosix, tz, sizeof(v.tzPosix));
  const char* iana = get(f, "tzIana");
  if (iana && strlen(iana) < sizeof(v.tzIana)) strlcpy(v.tzIana, iana, sizeof(v.tzIana));
  else v.tzIana[0] = 0;
  skyCity(v.tzIana, v.lat100, v.lon100);

  const char* days = get(f, "days");
  if (days) {                                            // the optional section was sent: take all of it
    const long d = (*days && strspn(days, "0123456789") == strlen(days)) ? atol(days) : -1;
    v.schoolDays = (d >= 0 && d <= 0x7F) ? (uint8_t)d : UNSET_DAYS;
    v.schoolStartMin = parseHm(get(f, "start"));
    v.schoolEndMin = parseHm(get(f, "end"));
    v.bedMin = parseHm(get(f, "bed"));
    v.wakeMin = parseHm(get(f, "wake"));
    for (int i = 0; i < MAX_BREAKS; i++) {
      char kf[4] = {'b', (char)('0' + i), 'f', 0}, kt[4] = {'b', (char)('0' + i), 't', 0};
      uint32_t from = 0, to = 0;
      const bool ok = parseYmd(get(f, kf), from) && parseYmd(get(f, kt), to) && from <= to;
      v.breaks[i] = ok ? care::DateRange{from, to} : care::DateRange{0, 0};
    }
  }

  r.ok = true;
  for (int i = 0; i < FIELD_COUNT; i++) if (r.err[i]) r.ok = false;
  r.netChanged = strcmp(v.ssid, cur.ssid) != 0 || strcmp(v.pass, cur.pass) != 0;
  const char* hol = get(f, "holiday");
  r.holiday = hol && strcmp(hol, "1") == 0;
  return r;
}

BootAct bootHoldStep(BootHold& h, bool pressed, uint32_t now) {
  if (pressed && !h.down) { h.down = true; h.since = now; h.hinted = h.erased = false; return BootAct::None; }
  if (!h.down) return BootAct::None;
  const uint32_t held = now - h.since;
  if (pressed) {
    if (!h.erased && held >= BOOT_ERASE_MS) { h.erased = true; return BootAct::Erase; }
    if (!h.hinted && held >= BOOT_HINT_MS) { h.hinted = true; return BootAct::Hint; }
    return BootAct::None;
  }
  h.down = false;                                        // released
  if (h.erased) return BootAct::None;                    // the erase screen is already up
  if (held >= BOOT_HINT_MS) return BootAct::Settings;
  return h.hinted ? BootAct::Cancel : BootAct::None;
}

}  // namespace setup_rules
