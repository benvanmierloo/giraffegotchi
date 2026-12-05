#pragma once
// Simulator stand-in for include/care_config.h (core/text.cpp reads the language
// constants from it; the firmware's header is not on the sim's include path
// because include/lv_conf.h would clash with tools/sim/lv_conf.h).
#define UI_LANG_NL 0
#define UI_LANG_EN 1
#define UI_DEFAULT_LANG UI_LANG_NL
// core/care.cpp (built for life.cpp's date maths) reads the default schedule from here too.
#define CARE_SCHOOL_DAYS 0x3E
#define CARE_SCHOOL_START_MIN 510
#define CARE_SCHOOL_END_MIN 930
#define CARE_BEDTIME_MIN 1200
#define CARE_WAKE_MIN 420
#define CARE_BIRTHDAY_MONTH 0   // none (as include/care_config.h); the sim sets one with --birthday
#define CARE_BIRTHDAY_DAY 0
