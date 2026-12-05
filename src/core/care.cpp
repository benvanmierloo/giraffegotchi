#include "care.h"
#include "care_config.h"

namespace care {

Schedule defaultSchedule() {
  Schedule s;
  s.schoolDays     = CARE_SCHOOL_DAYS;
  s.schoolStartMin = CARE_SCHOOL_START_MIN;
  s.schoolEndMin   = CARE_SCHOOL_END_MIN;
  s.bedtimeMin     = CARE_BEDTIME_MIN;
  s.wakeMin        = CARE_WAKE_MIN;
  s.birthdayMonth  = CARE_BIRTHDAY_MONTH;
  s.birthdayDay    = CARE_BIRTHDAY_DAY;
  for (int i = 0; i < MAX_BREAKS; i++) s.breaks[i] = {0, 0};
  return s;
}

bool inBreak(const Schedule& s, uint32_t ymd) {
  if (ymd == 0) return false;
  for (int i = 0; i < MAX_BREAKS; i++)
    if (s.breaks[i].from && ymd >= s.breaks[i].from && ymd <= s.breaks[i].to) return true;
  return false;
}

uint32_t ymdFromDays(int64_t z) {   // H. Hinnant's civil_from_days
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;
  const unsigned m = mp < 10 ? mp + 3 : mp - 9;
  const int64_t y = (int64_t)yoe + era * 400 + (m <= 2);
  return (uint32_t)(y * 10000 + m * 100 + d);
}

bool inSchool(const Schedule& s, uint32_t ymd, int wday, int minuteOfDay) {
  if (wday < 0 || wday > 6) return false;
  if (inBreak(s, ymd)) return false;
  if (!(s.schoolDays & (1u << wday))) return false;
  return minuteOfDay >= s.schoolStartMin && minuteOfDay < s.schoolEndMin;
}

bool inNight(const Schedule& s, int minuteOfDay) {
  if (s.bedtimeMin == s.wakeMin) return false;               // no night configured
  if (s.bedtimeMin > s.wakeMin)                              // wraps midnight (20:00 -> 07:00)
    return minuteOfDay >= s.bedtimeMin || minuteOfDay < s.wakeMin;
  return minuteOfDay >= s.bedtimeMin && minuteOfDay < s.wakeMin;
}

uint32_t catchUpWorldMs(const Schedule& s, int64_t lastSeenUtc, int64_t nowUtc, int tzOffsetMin) {
  if (lastSeenUtc == 0 || lastSeenUtc < CATCHUP_MIN_VALID_UTC || lastSeenUtc >= nowUtc) return 0;

  const int64_t maxEnd = lastSeenUtc + (int64_t)CATCHUP_MAX_DAYS * 86400;
  const int64_t end    = nowUtc < maxEnd ? nowUtc : maxEnd;
  uint64_t worldMs = 0;
  int64_t  ymdDay = INT64_MIN;
  uint32_t ymd = 0;
  // Walk the gap one minute at a time in local time (<= 20 160 steps).
  for (int64_t t = lastSeenUtc; t < end; t += 60) {
    const int64_t chunkS = (end - t) < 60 ? (end - t) : 60;
    const int64_t local  = t + (int64_t)tzOffsetMin * 60;
    int64_t days = local / 86400, secOfDay = local % 86400;
    if (secOfDay < 0) { secOfDay += 86400; days -= 1; }
    const int minute = (int)(secOfDay / 60);
    const int wday   = (int)(((days + 4) % 7 + 7) % 7);       // 1970-01-01 was a Thursday
    if (inNight(s, minute)) continue;                         // asleep: the world is paused
    if (days != ymdDay) { ymdDay = days; ymd = ymdFromDays(days); }   // a gap across a holiday counts right
    const uint64_t ms = (uint64_t)chunkS * 1000;
    worldMs += inSchool(s, ymd, wday, minute) ? ms / SCHOOL_SLOWDOWN : ms;
    if (worldMs >= CATCHUP_CAP_MS) return CATCHUP_CAP_MS;
  }
  return (uint32_t)worldMs;
}

int64_t nextEdgeUtc(const Schedule& s, int64_t nowUtc, int tzOffsetMin) {
  const int64_t tzS   = (int64_t)tzOffsetMin * 60;
  const int64_t local = nowUtc + tzS;
  int64_t day0 = local / 86400;
  if (local % 86400 < 0) day0 -= 1;                          // floor for pre-1970 / negative local
  const bool hasNight  = s.bedtimeMin != s.wakeMin;
  const bool hasSchool = s.schoolEndMin > s.schoolStartMin;  // an empty window has no edges
  for (int64_t d = day0; d <= day0 + 15; d++) {
    int cand[4], n = 0;
    if (hasNight) { cand[n++] = s.bedtimeMin; cand[n++] = s.wakeMin; }
    const int wday = (int)(((d + 4) % 7 + 7) % 7);
    if (hasSchool && (s.schoolDays & (1u << wday)) && !inBreak(s, ymdFromDays(d))) {
      cand[n++] = s.schoolStartMin; cand[n++] = s.schoolEndMin;
    }
    int64_t best = 0;
    for (int i = 0; i < n; i++) {
      const int64_t t = d * 86400 + (int64_t)cand[i] * 60 - tzS;
      if (t > nowUtc && (best == 0 || t < best)) best = t;
    }
    if (best) return best;
  }
  return 0;
}

int64_t timeCheckUtc(const Schedule& s, int checkMin, int64_t nowUtc, int tzOffsetMin, int64_t lastCheckUtc) {
  const int len = ((int)s.wakeMin - (int)s.bedtimeMin + 1440) % 1440;   // night length in minutes (0 = none)
  const int relC = ((checkMin - (int)s.bedtimeMin) % 1440 + 1440) % 1440;
  if (len == 0 || relC >= len) return 0;
  const int64_t tzS   = (int64_t)tzOffsetMin * 60;
  const int64_t local = nowUtc + tzS;
  int64_t sod = local % 86400;
  if (sod < 0) sod += 86400;
  const int64_t minuteStartUtc = nowUtc - sod % 60;
  const int relNow = (int)(((sod / 60 - s.bedtimeMin) % 1440 + 1440) % 1440);
  // The bedtime instant of the current night if it is night, else of the coming one.
  int64_t night = relNow < len ? minuteStartUtc - (int64_t)relNow * 60
                               : minuteStartUtc + (int64_t)(1440 - relNow) * 60;
  if (lastCheckUtc >= night) night += 86400;   // done tonight: the next night's
  return night + (int64_t)relC * 60;
}

}  // namespace care

namespace care {

uint32_t clockRetryDelayMs(uint32_t retriesDone, uint32_t firstMs) {
  uint32_t d = firstMs ? firstMs : 1;
  const uint32_t cap = d > CLOCK_RETRY_MAX_MS ? d : CLOCK_RETRY_MAX_MS;
  for (uint32_t i = 0; i < retriesDone && d < cap; i++) d = d > cap / 2 ? cap : d * 2;
  return d;
}

}  // namespace care
