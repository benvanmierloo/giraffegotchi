#pragma once
#include <stdint.h>

// Pure life-cycle logic (hatch-and-grow D1): egg warmth, stage from real days,
// style from care, stage-based care rates, naps and rig proportions per stage.
// Hardware-free (no Arduino includes), native-tested. main passes plain inputs:
// a UTC epoch (0 = clock unknown), the local UTC offset, elapsed ms.
namespace life {

enum class Stage : uint8_t { Egg, Baby, Kid, Teen, Grown };
enum class Style : uint8_t { None, Sparkly, Sporty, Sleepyhead, Foodie };
enum class Kind  : uint8_t { Unstarted, Egg, Hatched };
// What the care sites report. Each feeds one style counter (D10).
enum class CareKind : uint8_t { Clean, Play, Read, Snack, TuckIn };

static constexpr int NAME_BYTES = 17;       // UTF-8, 8 letters x 2 bytes + NUL ("" = not named yet)

// Gift bits (LifeRec::gifts): one accessory each (D9).
enum : uint8_t { GIFT_BOW = 1, GIFT_STAR = 2, GIFT_TIARA = 4, GIFT_SWEATBAND = 8, GIFT_NIGHTCAP = 16, GIFT_CHEF = 32 };

// One animal's life, saved verbatim under the NVS key "life" (design D4).
struct LifeRec {
  uint32_t hatchEpoch;          // UTC seconds of hatching; 0 = unknown / not hatched
  uint16_t awakeMin;            // powered-on minutes since hatch (no-clock fallback)
  uint16_t counters[4];         // sparkly, sporty, sleepyhead, foodie (saturating)
  char     name[NAME_BYTES];    // UTF-8, "" = not named yet
  uint8_t  kind;                // Kind
  uint8_t  stage;               // last stage reached (monotonic; Egg until hatched)
  uint8_t  celebrated;          // last stage whose party played (pending = stage > celebrated)
  uint8_t  warmth, tapPts;      // egg progress 0..100, and the share that came from taps (<= EGG_TAP_CAP)
  uint8_t  style;               // Style (None until grown-up)
  uint8_t  gifts;               // GIFT_* bitmask
};
static_assert(sizeof(LifeRec) == 40, "LifeRec is a saved layout (LifeSaveV1)");

// ---- stages on real days -------------------------------------------------
static constexpr uint32_t DAYS_PER_STAGE = 2;         // baby 1-2, kid 3-4, teen 5-6, grown 7+
Stage stageForDay(uint32_t day);                      // day >= 1 (0 counts as 1)

int64_t  daysFromCivil(int y, int m, int d);          // days since 1970-01-01 (proleptic Gregorian)
uint32_t ymdFromEpoch(int64_t utc, int tzOffsetMin);  // local yyyymmdd
// Hatch date = day 1: 30 Dec -> 1 Jan is day 3. Today before the hatch date -> 1.
uint32_t dayNumber(uint32_t hatchYmd, uint32_t todayYmd);
// Calendar day for a hatched record, or 0 when the clock or the hatch date is unknown.
uint32_t clockDay(const LifeRec& r, int64_t nowUtc, int tzOffsetMin);
// max(clock day, 1 + awakeMin/1440) (D3); clockDay 0 = unknown.
uint32_t effectiveDay(uint32_t clockDay, uint32_t awakeMin);
// Clock became valid while hatchEpoch == 0: hatchEpoch = now - awakeMin*60, so the
// calendar takes over without stepping back. Returns true when it adopted.
bool adoptClock(LifeRec& r, int64_t nowUtc);
// The boot/minute recompute: adopt the clock, then raise the stage (never lower it).
// Grown-up freezes the style. Returns true when the stage rose (a party is then pending).
bool refresh(LifeRec& r, int64_t nowUtc, int tzOffsetMin);
uint32_t currentDay(const LifeRec& r, int64_t nowUtc, int tzOffsetMin);   // effective day, for the age slot
inline bool partyPending(const LifeRec& r) { return r.kind == (uint8_t)Kind::Hatched && r.stage > r.celebrated; }
void tickAwake(LifeRec& r);                           // +1 powered-on minute (saturating)

// ---- records ---------------------------------------------------------------
void clear(LifeRec& r, Kind k);                       // zeroed record of that kind (Egg/Unstarted)
// Clamp every field of a loaded record; cut `name` to valid UTF-8 within NAME_BYTES.
void sanitize(LifeRec& r);
bool named(const LifeRec& r);

// ---- the name (D12) ---------------------------------------------------------------
// Letters only: A-Z, a-z and the nine accented letters e-acute e-grave e-circ e-diaeresis a-grave
// c-cedilla i-diaeresis o-diaeresis u-diaeresis (all U+00xx, so 2 bytes) in both cases. At most
// NAME_MAX_LETTERS, counted as letters, never bytes (8 x 2 bytes + NUL = NAME_BYTES). Stored
// "first upper, rest lower". All of these are pure and take a NAME_BYTES-sized buffer.
static constexpr int NAME_MAX_LETTERS = 8;
bool nameLetter(uint32_t codepoint);                  // is this an accepted name letter?
int  nameLetters(const char* utf8);                   // the letter count (0 for null / empty)
// Type one key (UTF-8, exactly one accepted letter) onto the end of `buf`. False, and `buf`
// unchanged, when the key isn't an accepted letter or the name already has 8 letters.
bool nameAppend(char* buf, const char* key);
void nameBackspace(char* buf);                        // drop the last letter (a no-op when empty)
// `buf` = the accepted letters of `src` (anything else is skipped), at most 8, first upper and the
// rest lower; always NUL-terminated within NAME_BYTES.
void nameFrom(char* buf, const char* src);
void setName(LifeRec& r, const char* src);            // nameFrom() into r.name

// ---- the egg (D6) -----------------------------------------------------------
static constexpr uint32_t EGG_PASSIVE_MS = 5000;      // 1 warmth point per 5 s: 100 points ~ 8.3 min
static constexpr uint8_t  EGG_TAP_PTS    = 2;         // per tap
static constexpr uint32_t EGG_TAP_GAP_MS = 250;       // at most one tap per 250 ms counts
static constexpr uint8_t  EGG_TAP_CAP    = 60;        // tap points cap: fastest hatch ~3.3 min
// Advance the egg: passive warmth for elapsedMs (remMs carries the fraction, not saved)
// plus `taps` presses (limited to one per EGG_TAP_GAP_MS of elapsed time, +1). True when
// warmth reaches 100 (it stays 100). No-op unless the record is an Egg.
bool eggStep(LifeRec& r, uint32_t& remMs, uint32_t elapsedMs, uint8_t taps);
uint8_t crackLevel(uint8_t warmth);                   // 0..3 cracks, at ~1/3, ~2/3, ~9/10
// Hatch: Hatched, Baby on day 1, its party already celebrated (the hatch is its own),
// no name yet. nowUtc 0 = clock unknown (hatchEpoch stays 0, awakeMin counts).
void hatch(LifeRec& r, int64_t nowUtc);

// ---- style from care (D10) -----------------------------------------------------
static constexpr uint8_t CARE_CAP_PER_HOUR = 4;
// Runtime-only mash limiter (not saved): per counter, its hour window start and points in it.
struct CareCap { uint32_t winStartMs[4]; uint8_t pts[4]; bool started[4]; };
// Count one care action for a hatched baby/kid/teen; true if it counted. nowMs = uptime.
bool noteCare(LifeRec& r, CareCap& cap, CareKind k, uint32_t nowMs);
Style decideStyle(const uint16_t counters[4]);        // highest normalised score; ties sparkly>sporty>sleepyhead>foodie; all zero = sparkly
uint8_t styleGift(Style s);
// The gift bits earned by the stages in (celebrated, stage] (D7: a skip gives every skipped
// gift): kid = bow, teen = star clip, grown-up = the style's gift (tiara/sweatband/nightcap/chef).
uint8_t giftsEarned(uint8_t celebrated, uint8_t stage, uint8_t style);
// The accessory worn: the newest gift (highest bit), 0 = none.
uint8_t wornGift(uint8_t gifts);                           // tiara / sweatband / nightcap / chef hat bit

// ---- stage-based care (D13) -----------------------------------------------------
// Rate on the decay and poop intervals: 256 = x1. Baby 384 (x1.5), kid 320 (x1.25), else 256.
uint16_t needRateQ8(Stage s);
struct NapPolicy { uint16_t awakeMin, napMin; };      // {0,0} = never naps
NapPolicy napPolicy(Stage s);                         // baby 90/20, kid 180/20, else none
// Hatch day is a home day (D11b): no school for an egg, while naming is pending,
// or for a baby on its first day.
bool schoolExempt(const LifeRec& r, uint32_t day);

// ---- rig proportions per stage (D8) -------------------------------------------------
struct StageProfile { float body, head, eyeBoost; };
StageProfile stageProfile(Stage s);                   // Egg/Grown = 1.0

}  // namespace life
