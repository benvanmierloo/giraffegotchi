#pragma once
#include <stddef.h>
#include <stdint.h>
#include "care.h"

// Hardware-free setup rules (first-time-setup D9): the POD the setup page fills
// and the settings blob stores, plus validation and fallbacks. No Arduino or NVS
// includes, so `bun native` can test it.
namespace setup_rules {

static constexpr int      MAX_BREAKS   = care::MAX_BREAKS;   // school-holiday ranges
static constexpr int      NAME_MAX_CP  = 12;       // child's name, code points
static constexpr uint16_t UNSET_MIN    = 0xFFFF;   // schedule minute: use the compiled default
static constexpr uint8_t  UNSET_DAYS   = 0xFF;     // school-day mask: use the compiled default
static constexpr int16_t  BRUSSELS_LAT100 = 5085, BRUSSELS_LON100 = 435;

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
  care::DateRange breaks[MAX_BREAKS];                       // yyyymmdd inclusive; 0 = unused
};

// All fields unset: empty strings, compiled-default schedule, Brussels sky, NL.
SetupValues emptyValues();

// Child's name: UTF-8; A-Z, a-z, U+00C0..U+00FF except x/÷ (U+00D7, U+00F7),
// space, hyphen, apostrophe (a phone's ’ counts as '); 1..12 code points after
// trimming spaces. cleanName writes the trimmed name (’ -> ') into out.
bool cleanName(const char* utf8, char* out, size_t outSize);
bool validName(const char* utf8);

// Why a name is refused: nullptr = fine, else "required" / "length" / "letters"
// (error codes the page translates).
const char* nameError(const char* utf8);

bool validDate(int y, int m, int d);         // a real calendar date, years 1900..2100
bool validYmd(uint32_t ymd);                 // yyyymmdd form of validDate

// care::defaultSchedule() with each stored field that is valid (start < end,
// bed != wake, a real birthday, ordered real break dates); invalid = default.
care::Schedule schedule(const SetupValues& v);

// The birthday to celebrate: the stored date when it is a real one, else the compiled
// CARE_BIRTHDAY_MONTH/DAY (0 = none, the shipped default). False with month = day = 0 when
// there is none: never a placeholder date (1 Jan used to be a false birthday every New Year).
bool birthday(const SetupValues& v, uint8_t& month, uint8_t& day);

const char* greetingName(const SetupValues& v);   // the child's name, or "" when unset/invalid

// Light POSIX TZ syntax check (D7/D9): std name + offset, optional DST name
// (+ offset) with two Mm.w.d[/time] rules. Names are letters or <...>.
bool validPosixTz(const char* rule);
static constexpr const char* BRUSSELS_TZ = "CET-1CEST,M3.5.0,M10.5.0/3";

// IANA zone -> sky city (degrees x100). False (and Brussels) when not listed.
bool skyCity(const char* iana, int16_t& lat100, int16_t& lon100);

// --- the setup page's POST /save (D5/D6), parsed + validated off-device ---
enum Field : uint8_t { F_NAME, F_BIRTH, F_SSID, F_PASS, F_TZ, FIELD_COUNT };
extern const char* const FIELD_KEYS[FIELD_COUNT];     // "name", "birth", "ssid", "pass", "tz"

struct Form {                                          // form-field lookup; nullptr = field absent
  const char* (*get)(void* ctx, const char* key);
  void* ctx;
};

struct FormResult {
  SetupValues v;                                       // the values to store (valid only when ok)
  const char* err[FIELD_COUNT];                        // error code per field, nullptr = fine
  bool ok;
  bool netChanged;                                     // network or password differ from `current`
  bool holiday;                                        // "holiday" = 1: send the pet to grandma's (settings mode)
};

// Fields: lang (nl|en), name, birth (YYYY-MM-DD), ssid, pass, tz (POSIX), tzIana,
// and the optional schedule: days (bitmask 0..127), start, end, bed, wake (HH:MM),
// b0f/b0t .. b5f/b5t (YYYY-MM-DD). Without `days` the schedule of `current` is
// kept. An empty pass keeps current's password for the same network; for another
// network it means an open one, refused when netSecured (the scan says it has a
// password). Invalid optional values fall back to the defaults (UNSET).
// holiday=1 sets FormResult::holiday (the caller ignores it outside settings mode).
FormResult parseForm(const Form& f, const SetupValues& current, bool netSecured);

// --- the BOOT button hold (D13), as a pure state machine fed the debounced level ---
static constexpr uint32_t BOOT_HINT_MS  = 3000;    // hint overlay; a release from here opens settings
static constexpr uint32_t BOOT_ERASE_MS = 10000;   // the erase screen opens at once (no release needed)
enum class BootAct : uint8_t { None, Hint, Settings, Erase, Cancel };
struct BootHold {
  bool     down = false;
  uint32_t since = 0;
  bool     hinted = false, erased = false;
};
// Call every poll. Hint once at 3 s held; Erase once at 10 s; on release: Settings
// when held 3..10 s, Cancel when a hint was shown but no action (closes it), else None.
BootAct bootHoldStep(BootHold& h, bool pressed, uint32_t nowMs);

}  // namespace setup_rules
