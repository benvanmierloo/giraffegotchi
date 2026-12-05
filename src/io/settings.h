#pragma once
#include <stdint.h>
#include "../core/care.h"
#include "../core/setup_rules.h"

// Grown-up settings (first-time-setup D8/D11): NVS namespace "setup", key "cfg",
// one versioned blob, kept apart from every pet save. begin() reads it once into
// RAM and closes the handle; writers are setup mode (Save, the Wi-Fi check, Later)
// and the dev seed. The pet's save::tick never touches it.
namespace settings {

void begin();                     // read the blob once (unknown magic/version/size = no settings)
bool present();                   // a valid blob was read or written
bool complete();                  // setup finished (or postponed with Later)
bool holidayPending();
bool seeded();                    // written by the developer seed (SETUP_SKIP)

const setup_rules::SetupValues& values();   // stored values, or emptyValues() when none

// Write the values (flags kept; a first write starts with every flag clear).
bool save(const setup_rules::SetupValues& v);
bool setComplete(bool on);
bool setHolidayPending(bool on);
bool setSeeded(bool on);
[[noreturn]] void factoryReset(); // D15: erase the whole NVS partition (settings + every pet key), then restart
bool forget();                    // remove the blob ("no settings"; dev re-seed / tests)

// Read-only accessors for other features (D11).
const char* childName();                          // "" when unset (UTF-8)
bool birthday(uint8_t& month, uint8_t& day);      // stored date, else CARE_BIRTHDAY_* (0 = none); false + 0/0 = none
uint8_t language();                               // UI_LANG_NL / UI_LANG_EN; UI_DEFAULT_LANG with no settings
const char* posixTz();                            // "" when unset (caller keeps its compiled fallback)
float lat();
float lon();
care::Schedule schedule();                        // settings over care::defaultSchedule()

}  // namespace settings
