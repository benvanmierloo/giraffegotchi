#include "life.h"
#include "care.h"
#include <string.h>

namespace life {

Stage stageForDay(uint32_t day) {
  if (day < 1) day = 1;
  const uint32_t s = 1 + (day - 1) / DAYS_PER_STAGE;     // 1 baby .. 4 grown (7+ -> 4)
  return (Stage)(s > 4 ? 4 : s);
}

// Howard Hinnant's days_from_civil.
int64_t daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int64_t)doe - 719468;
}

static int64_t daysFromYmd(uint32_t ymd) {
  return daysFromCivil((int)(ymd / 10000), (int)(ymd / 100 % 100), (int)(ymd % 100));
}

uint32_t ymdFromEpoch(int64_t utc, int tzOffsetMin) {
  const int64_t local = utc + (int64_t)tzOffsetMin * 60;
  int64_t days = local / 86400;
  if (local % 86400 < 0) days--;                          // floor for pre-1970
  return care::ymdFromDays(days);
}

uint32_t dayNumber(uint32_t hatchYmd, uint32_t todayYmd) {
  const int64_t d = daysFromYmd(todayYmd) - daysFromYmd(hatchYmd);
  return d < 0 ? 1 : (uint32_t)(d + 1);
}

uint32_t clockDay(const LifeRec& r, int64_t nowUtc, int tzOffsetMin) {
  if (r.kind != (uint8_t)Kind::Hatched || r.hatchEpoch == 0 || nowUtc < care::CATCHUP_MIN_VALID_UTC) return 0;
  return dayNumber(ymdFromEpoch(r.hatchEpoch, tzOffsetMin), ymdFromEpoch(nowUtc, tzOffsetMin));
}

uint32_t effectiveDay(uint32_t clockDay_, uint32_t awakeMin) {
  const uint32_t a = 1 + awakeMin / 1440;
  return clockDay_ > a ? clockDay_ : a;
}

bool adoptClock(LifeRec& r, int64_t nowUtc) {
  if (r.kind != (uint8_t)Kind::Hatched || r.hatchEpoch != 0 || nowUtc < care::CATCHUP_MIN_VALID_UTC) return false;
  r.hatchEpoch = (uint32_t)(nowUtc - (int64_t)r.awakeMin * 60);
  return true;
}

uint32_t currentDay(const LifeRec& r, int64_t nowUtc, int tzOffsetMin) {
  return effectiveDay(clockDay(r, nowUtc, tzOffsetMin), r.awakeMin);
}

bool refresh(LifeRec& r, int64_t nowUtc, int tzOffsetMin) {
  if (r.kind != (uint8_t)Kind::Hatched) return false;
  adoptClock(r, nowUtc);
  const Stage s = stageForDay(currentDay(r, nowUtc, tzOffsetMin));
  if ((uint8_t)s <= r.stage) return false;               // never backwards
  r.stage = (uint8_t)s;
  if (s == Stage::Grown && r.style == (uint8_t)Style::None)
    r.style = (uint8_t)decideStyle(r.counters);          // frozen from here on
  return true;
}

void tickAwake(LifeRec& r) { if (r.awakeMin < 0xFFFF) r.awakeMin++; }

void clear(LifeRec& r, Kind k) {
  memset(&r, 0, sizeof(r));
  r.kind = (uint8_t)k;
}

bool named(const LifeRec& r) { return r.name[0] != 0; }

// ---- the name -------------------------------------------------------------------
// Decode one letter (1 or 2 byte UTF-8) at `s`; returns its byte width, or 0 when it isn't one.
static int decodeAt(const char* s, uint32_t& cp) {
  const uint8_t c = (uint8_t)s[0];
  if (c < 0x80) { cp = c; return 1; }
  if ((c >> 5) == 6 && ((uint8_t)s[1] & 0xC0) == 0x80) { cp = ((uint32_t)(c & 0x1F) << 6) | ((uint8_t)s[1] & 0x3F); return 2; }
  return 0;
}

static uint32_t letterCase(uint32_t cp, bool upper) {
  if (cp < 0x80) {
    if (upper && cp >= 'a' && cp <= 'z') return cp - 32;
    if (!upper && cp >= 'A' && cp <= 'Z') return cp + 32;
    return cp;
  }
  // Latin-1: the accented capitals are the small letters - 0x20 (U+00C0..U+00DE).
  if (upper && cp >= 0xE0 && cp <= 0xFE) return cp - 0x20;
  if (!upper && cp >= 0xC0 && cp <= 0xDE) return cp + 0x20;
  return cp;
}

bool nameLetter(uint32_t cp) {
  if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z')) return true;
  switch (letterCase(cp, false)) {
    case 0xE9: case 0xE8: case 0xEA: case 0xEB: case 0xE0: case 0xE7: case 0xEF: case 0xF6: case 0xFC: return true;
  }
  return false;
}

int nameLetters(const char* s) {
  int n = 0;
  while (s && *s) {
    uint32_t cp;
    const int w = decodeAt(s, cp);
    s += w ? w : 1;
    n++;
  }
  return n;
}

static void putCp(char* out, size_t& o, uint32_t cp) {
  if (cp < 0x80) out[o++] = (char)cp;
  else { out[o++] = (char)(0xC0 | (cp >> 6)); out[o++] = (char)(0x80 | (cp & 0x3F)); }
}

void nameFrom(char* buf, const char* src) {
  size_t o = 0;
  int n = 0;
  while (src && *src && n < NAME_MAX_LETTERS) {
    uint32_t cp;
    const int w = decodeAt(src, cp);
    src += w ? w : 1;
    if (!w || !nameLetter(cp)) continue;
    putCp(buf, o, letterCase(cp, n == 0));
    n++;
  }
  buf[o] = 0;
}

bool nameAppend(char* buf, const char* key) {
  uint32_t cp;
  const int w = key ? decodeAt(key, cp) : 0;
  if (!w || key[w] != 0 || !nameLetter(cp)) return false;
  if (nameLetters(buf) >= NAME_MAX_LETTERS) return false;
  const size_t len = strlen(buf);
  if (len + (size_t)w >= (size_t)NAME_BYTES) return false;
  memcpy(buf + len, key, (size_t)w + 1);
  char tmp[NAME_BYTES];
  nameFrom(tmp, buf);
  memcpy(buf, tmp, strlen(tmp) + 1);
  return true;
}

void nameBackspace(char* buf) {
  size_t len = strlen(buf);
  if (!len) return;
  len--;
  while (len > 0 && ((uint8_t)buf[len] & 0xC0) == 0x80) len--;   // back to the lead byte
  buf[len] = 0;
}

void setName(LifeRec& r, const char* src) { nameFrom(r.name, src); }

// Drop a truncated or invalid UTF-8 tail (and force the NUL).
static void fixName(char* n) {
  n[NAME_BYTES - 1] = 0;
  const size_t len = strlen(n);
  size_t i = 0;
  while (i < len) {
    const uint8_t c = (uint8_t)n[i];
    const size_t w = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
    bool ok = w != 0 && i + w <= len;
    for (size_t k = 1; ok && k < w; k++) ok = ((uint8_t)n[i + k] & 0xC0) == 0x80;
    if (!ok) { n[i] = 0; return; }
    i += w;
  }
}

void sanitize(LifeRec& r) {
  if (r.kind > (uint8_t)Kind::Hatched) clear(r, Kind::Unstarted);
  if (r.stage > (uint8_t)Stage::Grown) r.stage = (uint8_t)Stage::Grown;
  if (r.kind == (uint8_t)Kind::Hatched) {
    if (r.stage < (uint8_t)Stage::Baby) r.stage = (uint8_t)Stage::Baby;
  } else {
    r.stage = 0;
  }
  if (r.celebrated > r.stage) r.celebrated = r.stage;
  if (r.warmth > 100) r.warmth = 100;
  if (r.tapPts > EGG_TAP_CAP) r.tapPts = EGG_TAP_CAP;
  if (r.tapPts > r.warmth) r.tapPts = r.warmth;
  if (r.style > (uint8_t)Style::Foodie) r.style = (uint8_t)Style::None;
  r.gifts &= 0x3F;
  fixName(r.name);
}

bool eggStep(LifeRec& r, uint32_t& remMs, uint32_t elapsedMs, uint8_t taps) {
  if (r.kind != (uint8_t)Kind::Egg) return false;
  remMs += elapsedMs;
  const uint32_t passive = remMs / EGG_PASSIVE_MS;
  remMs %= EGG_PASSIVE_MS;
  const uint32_t maxTaps = elapsedMs / EGG_TAP_GAP_MS + 1;   // one per gap, +1 for the press that opened it
  if (taps > maxTaps) taps = (uint8_t)maxTaps;
  uint32_t tp = (uint32_t)taps * EGG_TAP_PTS;
  const uint32_t room = r.tapPts >= EGG_TAP_CAP ? 0 : EGG_TAP_CAP - r.tapPts;
  if (tp > room) tp = room;
  r.tapPts = (uint8_t)(r.tapPts + tp);
  const uint32_t w = (uint32_t)r.warmth + passive + tp;
  r.warmth = w > 100 ? 100 : (uint8_t)w;
  return r.warmth >= 100;
}

uint8_t crackLevel(uint8_t w) { return w >= 90 ? 3 : w >= 66 ? 2 : w >= 33 ? 1 : 0; }

void hatch(LifeRec& r, int64_t nowUtc) {
  clear(r, Kind::Hatched);                               // a fresh life: counters 0, no name
  r.stage = r.celebrated = (uint8_t)Stage::Baby;
  r.warmth = 100;
  r.hatchEpoch = nowUtc >= care::CATCHUP_MIN_VALID_UTC ? (uint32_t)nowUtc : 0;
}

// Normalising references: the expected count for six days of balanced care (D10).
static const uint16_t REF[4] = {30, 40, 18, 18};

Style decideStyle(const uint16_t c[4]) {
  int best = 0;
  uint32_t bestScore = (uint32_t)c[0] * 256 / REF[0];
  for (int i = 1; i < 4; i++) {
    const uint32_t s = (uint32_t)c[i] * 256 / REF[i];
    if (s > bestScore) { best = i; bestScore = s; }      // strict > keeps the tie order
  }
  return (Style)(best + 1);                              // all zero -> sparkly
}

uint8_t styleGift(Style s) {
  switch (s) {
    case Style::Sparkly:    return GIFT_TIARA;
    case Style::Sporty:     return GIFT_SWEATBAND;
    case Style::Sleepyhead: return GIFT_NIGHTCAP;
    case Style::Foodie:     return GIFT_CHEF;
    case Style::None:       break;
  }
  return 0;
}

bool noteCare(LifeRec& r, CareCap& cap, CareKind k, uint32_t nowMs) {
  if (r.kind != (uint8_t)Kind::Hatched) return false;
  if (r.stage < (uint8_t)Stage::Baby || r.stage > (uint8_t)Stage::Teen) return false;
  int i = 0;
  switch (k) {
    case CareKind::Clean:  i = 0; break;
    case CareKind::Play:   i = 1; break;
    case CareKind::Read:
    case CareKind::TuckIn: i = 2; break;
    case CareKind::Snack:  i = 3; break;
  }
  if (!cap.started[i] || nowMs - cap.winStartMs[i] >= 3600000u) {
    cap.started[i] = true; cap.winStartMs[i] = nowMs; cap.pts[i] = 0;
  }
  if (cap.pts[i] >= CARE_CAP_PER_HOUR) return false;
  cap.pts[i]++;
  if (r.counters[i] < 0xFFFF) r.counters[i]++;
  return true;
}

uint16_t needRateQ8(Stage s) {
  switch (s) {
    case Stage::Baby: return 384;
    case Stage::Kid:  return 320;
    default:          return 256;
  }
}

NapPolicy napPolicy(Stage s) {
  switch (s) {
    case Stage::Baby: return {90, 20};
    case Stage::Kid:  return {180, 20};
    default:          return {0, 0};
  }
}

bool schoolExempt(const LifeRec& r, uint32_t day) {
  if (r.kind != (uint8_t)Kind::Hatched) return true;     // egg (or not started)
  if (!named(r)) return true;                            // naming pending
  return r.stage == (uint8_t)Stage::Baby && day <= 1;
}

uint8_t giftsEarned(uint8_t celebrated, uint8_t stage, uint8_t style) {
  uint8_t g = 0;
  for (uint8_t s = celebrated + 1; s <= stage; s++) {
    if (s == (uint8_t)Stage::Kid) g |= GIFT_BOW;
    else if (s == (uint8_t)Stage::Teen) g |= GIFT_STAR;
    else if (s == (uint8_t)Stage::Grown) g |= styleGift((Style)style);
  }
  return g;
}

uint8_t wornGift(uint8_t gifts) {
  for (uint8_t b = GIFT_CHEF; b; b >>= 1)
    if (gifts & b) return b;
  return 0;
}

StageProfile stageProfile(Stage s) {
  switch (s) {
    case Stage::Baby: return {0.45f, 0.62f, 1.15f};
    case Stage::Kid:  return {0.70f, 0.70f, 1.08f};
    case Stage::Teen: return {0.85f, 0.85f, 1.04f};
    default:          return {1.f, 1.f, 1.f};
  }
}

}  // namespace life
