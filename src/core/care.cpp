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
  return s;
}

bool inSchool(const Schedule& s, int wday, int minuteOfDay) {
  if (wday < 0 || wday > 6) return false;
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
  // Walk the gap one minute at a time in local time (<= 20 160 steps).
  for (int64_t t = lastSeenUtc; t < end; t += 60) {
    const int64_t chunkS = (end - t) < 60 ? (end - t) : 60;
    const int64_t local  = t + (int64_t)tzOffsetMin * 60;
    int64_t days = local / 86400, secOfDay = local % 86400;
    if (secOfDay < 0) { secOfDay += 86400; days -= 1; }
    const int minute = (int)(secOfDay / 60);
    const int wday   = (int)(((days + 4) % 7 + 7) % 7);       // 1970-01-01 was a Thursday
    if (inNight(s, minute)) continue;                         // asleep: the world is paused
    const uint64_t ms = (uint64_t)chunkS * 1000;
    worldMs += inSchool(s, wday, minute) ? ms / SCHOOL_SLOWDOWN : ms;
    if (worldMs >= CATCHUP_CAP_MS) return CATCHUP_CAP_MS;
  }
  return (uint32_t)worldMs;
}

}  // namespace care
