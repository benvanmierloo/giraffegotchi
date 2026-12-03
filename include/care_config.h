#pragma once

// Compiled-in care settings (kind-care-rules D11). Each one is #ifndef-guarded so
// a -D build flag can override it. No Arduino includes: env:native compiles this.
// These are the fallbacks; first-time-setup lets a grown-up override them at runtime.

// School days as a weekday bitmask, Sun = bit 0 .. Sat = bit 6. Default Mon-Fri.
#ifndef CARE_SCHOOL_DAYS
#define CARE_SCHOOL_DAYS 0x3E
#endif

// School window, minutes after local midnight: 08:30 .. 15:30 (end exclusive).
#ifndef CARE_SCHOOL_START_MIN
#define CARE_SCHOOL_START_MIN 510
#endif
#ifndef CARE_SCHOOL_END_MIN
#define CARE_SCHOOL_END_MIN 930
#endif

// Night window, minutes after local midnight: bedtime 20:00 .. wake 07:00 (wraps midnight).
#ifndef CARE_BEDTIME_MIN
#define CARE_BEDTIME_MIN 1200
#endif
#ifndef CARE_WAKE_MIN
#define CARE_WAKE_MIN 420
#endif

// Her birthday (placeholder; set the real date before gifting). No core rule uses
// it; candy-redesign reads it for decorations.
#ifndef CARE_BIRTHDAY_MONTH
#define CARE_BIRTHDAY_MONTH 1
#endif
#ifndef CARE_BIRTHDAY_DAY
#define CARE_BIRTHDAY_DAY 1
#endif

// UI language at boot (ui-text). UI_LANG_NL / UI_LANG_EN; Dutch by default.
// first-time-setup persists a choice and calls setLanguage() at boot.
#define UI_LANG_NL 0
#define UI_LANG_EN 1
#ifndef UI_DEFAULT_LANG
#define UI_DEFAULT_LANG UI_LANG_NL
#endif
