#pragma once
#include <stdint.h>

// Sky city table (first-time-setup D7): common European IANA zones -> city
// coordinates for sunrise/sunset. Pure data, Arduino-free (native-tested through
// setup_rules::skyCity). Any zone not listed uses Brussels.
struct SkyCity { const char* iana; int16_t lat100, lon100; };   // degrees x100
extern const SkyCity SKY_CITIES[];
extern const int SKY_CITY_COUNT;
