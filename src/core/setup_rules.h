#pragma once
#include <stdint.h>

// Hardware-free setup rules (first-time-setup D9): the POD the setup page fills
// and the settings blob stores, plus validation and fallbacks. No Arduino or NVS
// includes, so `bun native` can test it.
namespace setup_rules {

static constexpr int      MAX_BREAKS   = 6;        // school-holiday ranges
static constexpr int      NAME_MAX_CP  = 12;       // child's name, code points
static constexpr uint16_t UNSET_MIN    = 0xFFFF;   // schedule minute: use the compiled default
static constexpr uint8_t  UNSET_DAYS   = 0xFF;     // school-day mask: use the compiled default
static constexpr int16_t  BRUSSELS_LAT100 = 5085, BRUSSELS_LON100 = 435;

struct Range { uint32_t from, to; };               // yyyymmdd, inclusive; 0 = unused

// Everything a grown-up sets on the page. Mirrors the settings blob (D8) without
// its header (magic, version, flags), so the blob is { header, SetupValues }.
struct SetupValues {
  uint8_t  lang;                    // 0 = NL, 1 = EN (UI_LANG_*)
  char     childName[25];           // <= 12 code points, UTF-8, NUL-terminated; "" = unset
  uint8_t  birthMonth, birthDay;    // month 0 = unset
  uint16_t birthYear;               // 0 = unset
  char     ssid[33];                // "" = no network (no boot sync)
  char     pass[65];
  char     tzIana[41];              // browser zone name, "" = unknown
  char     tzPosix[48];             // derived or overridden POSIX rule, "" = compiled default
  int16_t  lat100, lon100;          // sky city, degrees x100
  uint8_t  schoolDays;              // weekday bitmask, Sun = bit 0; UNSET_DAYS = default
  uint8_t  pad;
  uint16_t schoolStartMin, schoolEndMin, bedMin, wakeMin;   // UNSET_MIN = default
  Range    breaks[MAX_BREAKS];
};

// All fields unset: empty strings, compiled-default schedule, Brussels sky, NL.
SetupValues emptyValues();

}  // namespace setup_rules
