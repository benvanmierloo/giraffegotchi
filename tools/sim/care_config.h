#pragma once
// Simulator stand-in for include/care_config.h (core/text.cpp reads the language
// constants from it; the firmware's header is not on the sim's include path
// because include/lv_conf.h would clash with tools/sim/lv_conf.h).
#define UI_LANG_NL 0
#define UI_LANG_EN 1
#define UI_DEFAULT_LANG UI_LANG_NL
