#include "settings.h"
#include "care_config.h"
#include <Arduino.h>
#include <Preferences.h>
#include <nvs_flash.h>
#include <esp_system.h>
#include <string.h>

namespace {
const char*   NS = "setup";
const char*   KEY = "cfg";
const uint8_t MAGIC = 0x53, VERSION = 1;
enum : uint8_t { F_COMPLETE = 1 << 0, F_HOLIDAY = 1 << 1, F_SEEDED = 1 << 2 };

struct SettingsV1 {
  uint8_t magic, version, flags, pad;
  setup_rules::SetupValues v;
};
static_assert(sizeof(SettingsV1) == 284, "settings v1 layout is fixed (on-device blobs): bump VERSION to change it");

SettingsV1 s_blob;
bool s_present = false;

bool write() {
  Preferences p;
  if (!p.begin(NS, false)) { Serial.println("[setup] settings: NVS open FAILED"); return false; }
  const size_t n = p.putBytes(KEY, &s_blob, sizeof(s_blob));
  p.end();
  s_present = n == sizeof(s_blob);
  Serial.printf("[setup] settings: write %s (%u B, flags 0x%02X)\n", s_present ? "ok" : "FAILED",
                (unsigned)sizeof(s_blob), s_blob.flags);
  return s_present;
}

bool setFlag(uint8_t f, bool on) {
  if (!s_present) return false;
  const uint8_t was = s_blob.flags;
  s_blob.flags = on ? (s_blob.flags | f) : (s_blob.flags & ~f);
  return s_blob.flags == was ? true : write();
}
}  // namespace

namespace settings {

void begin() {
  s_blob = {};
  s_blob.v = setup_rules::emptyValues();
  s_present = false;
  Preferences p;
  if (p.begin(NS, true)) {               // read-only open fails cleanly when the namespace is new
    SettingsV1 b;
    const size_t len = p.getBytesLength(KEY);
    if (len == sizeof(b) && p.getBytes(KEY, &b, sizeof(b)) == sizeof(b) && b.magic == MAGIC &&
        b.version == VERSION) {
      b.v.childName[sizeof(b.v.childName) - 1] = 0;   // never trust a stored string's terminator
      b.v.ssid[sizeof(b.v.ssid) - 1] = 0;
      b.v.pass[sizeof(b.v.pass) - 1] = 0;
      b.v.tzIana[sizeof(b.v.tzIana) - 1] = 0;
      b.v.tzPosix[sizeof(b.v.tzPosix) - 1] = 0;
      s_blob = b;
      s_present = true;
    } else if (len) {
      Serial.printf("[setup] settings: unknown blob (%u B) ignored\n", (unsigned)len);
    }
    p.end();
  }
  if (!s_present) Serial.println("[setup] settings: none");
  else
    Serial.printf("[setup] settings: complete=%d seeded=%d lang=%s network=%s\n", complete(), seeded(),
                  s_blob.v.lang == UI_LANG_EN ? "EN" : "NL", s_blob.v.ssid[0] ? "set" : "none");
}

bool present() { return s_present; }
bool complete() { return s_present && (s_blob.flags & F_COMPLETE); }
bool holidayPending() { return s_present && (s_blob.flags & F_HOLIDAY); }
bool seeded() { return s_present && (s_blob.flags & F_SEEDED); }

const setup_rules::SetupValues& values() { return s_blob.v; }

bool save(const setup_rules::SetupValues& v) {
  if (!s_present) s_blob.flags = 0;
  s_blob.magic = MAGIC;
  s_blob.version = VERSION;
  s_blob.pad = 0;
  s_blob.v = v;
  return write();
}

bool setComplete(bool on) { return setFlag(F_COMPLETE, on); }
bool setHolidayPending(bool on) { return setFlag(F_HOLIDAY, on); }
bool setSeeded(bool on) { return setFlag(F_SEEDED, on); }

bool forget() {
  Preferences p;
  if (!p.begin(NS, false)) return false;
  const bool ok = p.remove(KEY);
  p.end();
  s_present = false;
  s_blob = {};
  s_blob.v = setup_rules::emptyValues();
  Serial.printf("[setup] settings: forgotten (%s)\n", ok ? "ok" : "nothing stored");
  return ok;
}

const char* childName() { return s_present ? s_blob.v.childName : ""; }

bool birthday(uint8_t& month, uint8_t& day) {
  if (s_present && s_blob.v.birthMonth) { month = s_blob.v.birthMonth; day = s_blob.v.birthDay; }
  else { month = CARE_BIRTHDAY_MONTH; day = CARE_BIRTHDAY_DAY; }
  return month != 0;
}

uint8_t language() { return s_present ? s_blob.v.lang : (uint8_t)UI_DEFAULT_LANG; }
const char* posixTz() { return s_present ? s_blob.v.tzPosix : ""; }
float lat() { return s_blob.v.lat100 / 100.0f; }
float lon() { return s_blob.v.lon100 / 100.0f; }

care::Schedule schedule() { return setup_rules::schedule(s_blob.v); }   // emptyValues() -> the defaults

}  // namespace settings

namespace settings {
void factoryReset() {
  Serial.println("[boot] factory reset: erasing NVS");
  Serial.flush();
  nvs_flash_deinit();
  const esp_err_t e = nvs_flash_erase();
  Serial.printf("[boot] nvs erase: %s\n", e == ESP_OK ? "ok" : "FAILED");
  Serial.flush();
  esp_restart();
  for (;;) {}
}
}  // namespace settings
