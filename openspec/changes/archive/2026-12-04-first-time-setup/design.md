# Design

## Context

The motivation is in `proposal.md`, and the behaviour is in `specs/device-setup/spec.md`. This section covers only the code on `main` and the sibling plans that shape the design.

- **`src/main.cpp` `syncTime()`** runs first in `setup()` after the pose buffer, and *before* LVGL.
  - It joins `WIFI_SSID`/`WIFI_PW` (10 s cap), calls `configTzTime(TZ, …)`, waits up to 8 s for the time, then `WiFi.disconnect(true)` and `WIFI_OFF`.
  - The comment explains the order: "Built after LVGL's object tree, the driver failed to init its rx buffers."
  - `WiFi.begin` is called without `WiFi.persistent(false)`, so the Arduino core may also keep the credentials in the Wi-Fi driver's own NVS area (unverified; D15 covers it either way).
- **`tools/load_env.py`** turns `.env` into `-D` flags: `WIFI_SSID`, `WIFI_PW` and `TZ` as strings, `LAT`/`LON` as numbers. Fallbacks in `main.cpp` are empty credentials, US Central time and Texas coordinates. The sky's sunrise and sunset use `LAT`/`LON`.
- **Heap**, measured in `openspec/changes/archive/2026-12-03-migrate-render-to-lvgl/baseline.md` (free / largest 8-bit block):

  | Point | free | largest |
  |---|---|---|
  | boot | 244,160 | 110,580 |
  | after the 72 KB pose buffer | 170,428 | 38,900 |
  | LVGL + display + draw buffer + 19 KB ball + scene | 128,744 | 38,900 |
  | Wi-Fi STA connected (normal boot) | ~70,000 | 9,204–13,812 |
  | Wi-Fi off | 105,488 | 15,860 |

  The Wi-Fi STA driver costs about 57 KB. With the pet running, the largest free block is only 13–16 KB.
- **`src/io/save.cpp`** stores the pet's care in NVS namespace `"giraffe"`, key `"pet"`. The agreed save layout across the changes is one separately versioned NVS slot per feature: care stays v2 on `"pet"` (`kind-care-rules`), life stages use `"life"` (`hatch-and-grow`), play uses `"play"` (`play-and-games`) and the grove uses `"grove"` (`grove-and-rooms`). Each slot checks its own size and version and falls back to fresh for anything unknown.
- **`kind-care-rules`** adds `include/care_config.h` with `#ifndef` defaults: `CARE_SCHOOL_DAYS`, `CARE_SCHOOL_START_MIN`/`END_MIN`, `CARE_BEDTIME_MIN`/`WAKE_MIN`, `CARE_BIRTHDAY_MONTH`/`DAY`. It also adds `care::Schedule` (school days and times, bedtime, wake, birthday), `care::defaultSchedule()`, and `inSchool`/`inNight`/`catchUpWorldMs`, each taking a `const Schedule&`, in `src/core/care.*`. `main` holds `s_schedule`. It also adds the away/grandma flag in the save, and `Pet::state()/restore()`. It also adds `ui-text`: hardware-free `src/core/text.{h,cpp}` with `tr(TextId)`, a runtime `setLanguage(Lang)`, the compiled default `UI_DEFAULT_LANG` (NL) in `care_config.h`, `ui::relabel()`, and a native test that keeps every table byte ASCII until the candy font lands.
- **GPIO0** is wired to the board's BOOT button (pulled up, low when pressed). Nothing in `src/` uses it. It is a strapping pin: held low *at reset*, the chip enters the ROM download mode instead of running the firmware. The EN/RST button is a hardware reset that firmware can't read.
- **The picker** opens after holding BOOK for 800 ms. It is built on open and deleted on close, and its bottom row holds Back and More (`pickerButton`).
- **`include/lv_conf.h`:** `LV_USE_QRCODE 0`; the only fonts are Montserrat 12/14 (ASCII). `candy-redesign` plans Fredoka with `0xC0–0xFF`.
- **Partitions:** `no_ota.csv`, a 2 MB app slot. LVGL firmware is projected at 1.35–1.45 MB.

## Goals / Non-Goals

**Goals:**
- Run the portal only where there is plenty of heap, and never next to the pet.
- Store settings once, read them once at boot, and keep them apart from the pet save.
- Keep validation and fallbacks hardware-free, so `bun native` can check them with a few cases.
- Leave `hatch-and-grow`'s boot order untouched: setup sits entirely in front of it.

**Non-Goals:**
- Live settings changes while the pet runs. Every settings change applies through a restart.
- Styling. The setup screens are plain LVGL; `candy-redesign` may restyle them later.

## Decisions

### D1. Who does the setup: a parent with a phone, then the child meets the egg

The flow on a factory-fresh device:
1. Language screen (Nederlands preselected) → Next.
2. Join screen: the Wi-Fi QR, the network name and password in text, and 3 numbered steps. A small "Later" button sits in the corner.
3. When a phone joins the access point, the screen changes to "Open the page that popped up, or scan this", with a URL QR (`http://192.168.4.1/`).
4. The parent fills in the page and taps Save. The page says "Look at the pet's screen now."
5. The device shows "Joining <network>…", then either "Connected! It's 16:05" and a restart, or the failure choices.
6. Restart → normal boot → an egg (`hatch-and-grow`; every animal starts as its own egg).

The child never sees a form. The only kid-facing step is the egg.

### D2. Setup mode is its own boot path, entered and left by restart

`setup()` gains a gate before anything heavy:

```
settings::begin();                 // read blob into RAM, close the NVS handle
bootButtonInit();                  // GPIO0 INPUT_PULLUP, read only after boot (D13)
if (!settings::complete() || bootIntent() == Settings) setupmode::run();  // never returns
// ... today's normal boot: pose buffer, syncTime(), LVGL, scene ...
```

- **Setup mode allocates none of the pet's memory:** no pose buffer (72 KB), no ball buffer (19 KB), no scene and no rig parts. It brings up LVGL with its own small screen, then the access point.
- **It always leaves by `esp_restart()`.** The pet's heap layout is the same as today on every normal boot.
- **The boot intent** ("open settings") is a word in `RTC_NOINIT_ATTR` memory with a magic value. It is trusted only when `esp_reset_reason() == ESP_RST_SW`, and it is **cleared as soon as it is read**. So it survives the restart that opens settings, the restart that leaves settings mode goes back to the pet instead of looping, and a power cut while in settings mode boots back into the pet.
- First-time setup is driven by the NVS "complete" flag instead, so it survives power cuts (spec: abandoned setup).

*Alternative:* open the portal as a modal over the running pet. Rejected:
- The normal-mode heap with Wi-Fi up is about 70 KB free, with a 9–14 KB largest block. WebServer, DNSServer and the phone's parallel TCP connections would leave roughly 40 KB or less, below the project gate.
- The Wi-Fi driver already failed to start once after the LVGL tree was built.

### D3. Phone captive portal over the alternatives

| Option | Verdict |
|---|---|
| **SoftAP + captive portal** (chosen) | Any phone with a camera and a browser; no app. Wi-Fi is already linked into the firmware. `WebServer` and `DNSServer` ship with the Arduino core. Free text, dates, times and checkboxes are easy on a phone. |
| LVGL keyboard on the device | WPA passwords are often 12–63 mixed-case characters with symbols. That is error-prone on a 320×240 resistive panel with fingers. Birthdate, times, a timezone list and holiday ranges would each need on-device UI, which means a lot of flash and work. The `hatch-and-grow` keyboard is letters-only. Kept as a non-goal fallback. |
| BLE provisioning | It needs a dedicated phone app or Web Bluetooth, and iPhone browsers have no Web Bluetooth. Espressif's provisioning app carries only Wi-Fi credentials, so the name, birthdate and schedule would need custom endpoints anyway. It also links the Bluetooth stack, a large new flash and heap cost on a device with no PSRAM. Rejected. |
| WiFiManager-style library | Its own UI and its own credential storage. Custom bilingual fields and our validation are awkward. A hand-written portal is about the same size. Rejected. |

### D4. Access point, QR and captive behaviour

- **Name:** `ImagiGotchi-XXXX`, where `XXXX` is the last two MAC bytes in hex, so two devices in one house don't clash. The setup screen and the page title read "ImagiGotchi". **Security:** WPA2, with a random 8-character password (letters and digits without 0/O/1/l) from `esp_random()` for each session. **Clients:** at most 2.
- **QR codes** use `lv_qrcode` (`LV_USE_QRCODE 1`, about 140 px). The join code is `WIFI:T:WPA;S:<name>;P:<pw>;;`. The second code is the URL. The QR buffer is 1-bit, a few KB at most.
- **Station joined:** detected with `WiFi.softAPgetStationNum()` polled in the setup loop, which switches the screen to step 3.
- **Captive behaviour:** `DNSServer` answers every name with `192.168.4.1`. `WebServer.onNotFound` replies with a 302 to `http://192.168.4.1/`. Android's `/generate_204` and Apple's `/hotspot-detect.html` then show the sign-in sheet.
- **The scan** (`WiFi.scanNetworks()`) runs once in STA mode *before* the AP starts. Up to 16 results are cached as SSID + RSSI + open flag, deduplicated and sorted by strength. A "Scan again" link on the page re-scans in `WIFI_AP_STA` mode. This can briefly drop the phone, and the page says so and retries. Scanning while the AP runs is avoided otherwise.

### D5. The page lives in firmware and is bilingual

- **One self-contained HTML page** (inline CSS and JS, no outside fonts or scripts) is stored as a gzipped `const uint8_t[]` in flash. It is generated from `src/setup/portal.html` by a small pre-build step in `tools/` and sent with `Content-Encoding: gzip` straight from flash. It doesn't use LittleFS: `parts-all-animals` removes the sprite filesystem path, and the page must not need `bun uploadfs`.
- **Endpoints:**
  - `GET /`: the page.
  - `GET /cfg.json`: current values (no password; `hasPassword: true`), the scan list, the stored timezone (IANA name and rule), the language and the mode (first time / settings).
  - `POST /save`: form-encoded; returns JSON `{ok}` or `{errors: {field: code}}`.
  - `POST /scan`: re-scan.
  - `GET /ping`: activity keep-alive.
  - `POST /reset`: factory reset, settings mode only, with a typed confirm word.
- **Languages:** the page has a `{nl:{…}, en:{…}}` string table in its JS. It starts in the language from `/cfg.json` (the device's choice), and a Nederlands | English switch at the top re-labels in place. Error codes are translated on the page, so the device only sends codes.
- **Validation is on the device** (D9). The page's own checks are just for convenience.

### D6. The Wi-Fi check runs in setup mode, after the AP is gone

On a valid Save:
1. The settings blob is written. First time: `complete = 0`. Settings mode: `complete` stays 1.
2. The device replies, waits about 1 s so the reply leaves, then stops `DNSServer` and `WebServer` and calls `WiFi.softAPdisconnect(true)`.
3. `WIFI_STA`, then `begin(ssid, pass)` with a 15 s cap, `configTzTime(tz, …)`, and up to 8 s for the time.
4. **On success:** `complete = 1`, the screen shows the local time for 3 s, then a restart into the pet.
5. **On failure:** "Fix Wi-Fi" restarts into setup mode (first time: the NVS flag reopens it; settings: the boot intent is set). "Continue without Wi-Fi" sets `complete = 1` and restarts.

When the network and password did not change in settings mode, the check is skipped and the device restarts at once. An empty password field keeps the stored password only when the network name is unchanged; for a different network it means an open network.

*Alternative:* test the join in `WIFI_AP_STA` while the phone is still connected, so the page can show the result. Rejected: the AP has to follow the home network's channel, which drops the phone mid-check on many networks. The device's screen is the reliable place for the result.

### D7. Timezone: detected from the phone, any zone, no list

The ESP32 needs a POSIX TZ rule, but the browser gives only an IANA name (`Intl.DateTimeFormat().resolvedOptions().timeZone`) and its UTC offsets for any instant (`Date.getTimezoneOffset()`). The parent never sees a timezone list.

**Deriving the rule in the page's JavaScript:**
1. Read the offsets at 1 January and 1 July of the current year. If they are equal, the zone has no summer time, and the rule is the fixed `STD<offset>` (POSIX sign inverted, for example `XST-5:30` for UTC+5:30).
2. Otherwise, the standard offset is the smaller of the two local offsets, and the summer offset is the larger. Scan the year day by day to find the two days where the offset changes, then narrow each to the hour by bisection.
3. Express each change as `Mm.w.d/h`: month, week of the month (`5` = last, when the same weekday a week later falls in the next month), weekday, and local hour before the change. This gives, for example, `XST-1XDT,M3.5.0/2,M10.5.0/3` for Brussels (names don't affect the time).
4. **Self-check:** evaluate the derived rule in JavaScript for every day of the next year, and compare it with the browser's real offsets. A mismatch counts as detection failed.
5. **On failure** (no `Intl`, odd rules, mismatch), use Europe/Brussels: `CET-1CEST,M3.5.0,M10.5.0/3`.

- **Advanced field:** a collapsed "Advanced" section shows the derived rule in a text field. A grown-up can paste another POSIX rule there. The device checks only its syntax (D9).
- **Name style:** zone names use plain letters (`XST`/`XDT`), not the `<+01>` angle-bracket form, because newlib's support for angle brackets is not verified. Story 3 confirms the rule on the device by showing the local time after the Wi-Fi check.
- **Storage:** settings keep the rule and the IANA name (for display and for the sky's city lookup).

**Sky location:** the sky's sunrise and sunset need a latitude and longitude. A small firmware table of about 25 common European zones maps the IANA name to city coordinates: Brussels, Amsterdam, Luxembourg, Paris, Berlin, London, Dublin, Madrid, Lisbon, Rome, Vienna, Zurich, Copenhagen, Stockholm, Oslo, Helsinki, Warsaw, Prague, Budapest, Athens and others. Any other zone uses Brussels. This replaces `.env`'s `LAT`/`LON`. The compiled fallbacks in `main.cpp` also become Brussels.

- *Browser geolocation was rejected:* it needs a permission prompt, and browsers allow it only on secure (HTTPS) pages, while the portal is plain HTTP. It would not work at all.

**Why this replaces the earlier table-only plan:** the user wants the parent to make no timezone choice. The derivation covers any zone, including the summer-time rule, with no list to keep up. The self-check and the Brussels fallback keep a bad detection from going unnoticed. The device also shows the local time after the Wi-Fi check, so the parent can see it is right. A table is still needed for coordinates, but not for the time, and a missing city only shifts sunrise and sunset by minutes.

### D8. Settings storage: own namespace, own version, written only by setup

```
struct SettingsV1 {             // NVS namespace "setup", key "cfg", ~330 B
  uint8_t  magic;               // 0x53
  uint8_t  version;             // 1
  uint8_t  flags;               // b0 complete, b1 holidayPending, b2 seeded
  uint8_t  lang;                // 0 = NL, 1 = EN
  char     childName[25];       // <= 12 code points, UTF-8, NUL-terminated; "" = unset
  uint16_t birthYear;           // 0 = unset
  uint8_t  birthMonth, birthDay;// month 0 = unset
  char     ssid[33];
  char     pass[65];
  char     tzIana[41];          // browser zone name, "" = unknown
  char     tzPosix[48];          // derived or overridden POSIX rule
  int16_t  lat100, lon100;      // sky city, degrees x100 (from the IANA table, else Brussels)
  uint8_t  schoolDays;          // bitmask, Sun = bit 0
  uint16_t schoolStartMin, schoolEndMin, bedMin, wakeMin;   // 0xFFFF = use compiled default
  struct { uint32_t from, to; } breaks[6];                  // yyyymmdd inclusive; 0 = unused
};
```

- **Reads:** `settings::begin()` reads the blob once into RAM, then `prefs.end()` closes the handle. A wrong magic, an unknown version or a wrong size means "no settings", and the device goes to first-time setup. There is no boot loop.
- **A future settings v2** reads v1 and migrates it, like the other slots do.
- **Writers:** only setup mode (Save, the Wi-Fi check result, Later) and one write in normal boot to clear `holidayPending`. The pet's `save::tick` never touches this namespace.
- **Why a separate namespace and key avoids collisions:**
  - It follows the agreed one-slot-per-feature layout. Each slot (`"pet"`, `"life"`, `"play"`, `"grove"`, `"cfg"`) owns its own version, so no change has to know another's layout.
  - A bump or fresh fallback of any pet slot, or `hatch-and-grow`'s "reset to egg" debug key, can't wipe the Wi-Fi or the child's name. A settings bump can't wipe a pet.
  - Different writers and lifetimes: settings change a few times a year from setup mode, while the pet save changes every few minutes.

### D9. Hardware-free rules: `src/core/setup_rules.{h,cpp}`

These are pure functions over a POD `SetupValues`, which mirrors the blob without NVS:
- `validName(utf8)`: decodes UTF-8 and accepts A–Z, a–z, U+00C0–U+00FF except × and ÷, space, hyphen and apostrophe. It requires 1–12 code points and trims spaces.
- `validDate(y, m, d)`.
- `validPosixTz(rule)`: a light syntax check (length, allowed characters, a std name and offset, optional DST name and two `Mm.w.d[/h]` parts).
- `skyCity(iana)`: the IANA → coordinates lookup, with the Brussels fallback.
- `schedule(values)`: returns a `care::Schedule` starting from `care::defaultSchedule()`, with each field from settings when valid (for example, end ≤ start keeps the default), plus the holiday ranges.
- `greetingName(values)`: returns the name or "".

**Tests:** `test/test_setup/test_setup.cpp` gets 4–5 cases: "Chloë" accepted; an emoji and a 13-letter name refused; 31 Feb refused; a bad school time falls back; the 20 Dec – 4 Jan break across New Year. `[env:native]` `build_src_filter` gains `+<core/setup_rules.cpp>`.

### D10. Fill `kind-care-rules`' `care::Schedule`, extended with holiday ranges

`kind-care-rules` already passes a schedule into every schedule function (its design D5). `main` holds `care::Schedule s_schedule = care::defaultSchedule()`, built from `care_config.h`, and gives it to `inSchool`, `inNight` and `catchUpWorldMs`. Its `Schedule` has school days and times, bedtime, wake and the birthday, but no holiday ranges. So this change makes two small edits to `src/core/care.{h,cpp}`:

- **Extend `care::Schedule`** with `struct { uint32_t from, to; } breaks[6];` (yyyymmdd, inclusive; 0 = unused). `defaultSchedule()` leaves them all 0.
- **`inSchool` also takes the local date:** `inSchool(const Schedule&, int ymd, int wday, int minuteOfDay)`. It returns false when `ymd` is inside a break. `catchUpWorldMs` already walks local minutes, so it passes each minute's date, and a gap across a holiday is counted correctly. The callers in `main` and `kind-care-rules`' tests pass the date (tests can pass any date outside a break).

No other signature changes. `inNight` and `catchUpWorldMs` keep their signatures.

**Filling it:** at boot, right after `settings::begin()`, `s_schedule = setup_rules::schedule(settings)`. It starts from `care::defaultSchedule()` and replaces each field that has a valid stored value: `schoolDays`, `schoolStartMin`/`EndMin`, `bedtimeMin`/`wakeMin`, `birthdayMonth`/`Day` (from the birthdate) and `breaks`. With no settings, it returns `care::defaultSchedule()` unchanged, so behaviour is identical to `kind-care-rules` alone.

### D11. Read-only accessors for other features

These are in `src/io/settings.h`:

```
namespace settings {
  bool        complete();
  const char* childName();                    // "" when unset (UTF-8)
  bool        birthday(uint8_t& month, uint8_t& day);   // false/month 0 = none
  uint8_t     language();                     // 0 NL, 1 EN
  const char* posixTz();  float lat();  float lon();
  care::Schedule schedule();                  // settings applied over care::defaultSchedule()
}
```

- `birthday()` returns the stored date. If unset, it returns `CARE_BIRTHDAY_MONTH/DAY` (month 0 = none, `candy-redesign`'s convention). The same values fill `s_schedule.birthdayMonth/Day`.
- **`candy-redesign`'s date decor** switches from the macros to `settings::birthday()`. Its banner and greetings build "<greeting>, <name>!" through `ui-text` when `childName()[0]`, else "<greeting>!".
- **Order:** if `candy-redesign` lands first, this change makes that switch (task 6). If it lands later, it uses the accessor from the start.
- The child's name is never the pet's name. `hatch-and-grow` keeps its own `LifeRec.name`.

### D12. Language

- **Device setup screens:** the language screen is the only one shown before a language is known. It uses two fixed labels, "Nederlands" and "English", and calls `setLanguage()` on the choice.
- **Strings:** the following screens use `ui-text`'s `tr()`, with new `TextId` rows (`SetupJoin`, `SetupOpenPage`, `SetupJoining`, `SetupConnected`, `SetupFailed`, `SetupFix`, `SetupOffline`, `SetupLater`, `SetupGrownups`, `SetupReset`, …) in both languages.
- **Normal boot:** `setLanguage(settings::language())` runs right after `settings::begin()`, before any label is built. With no settings, `UI_DEFAULT_LANG` (NL) stays.
- **The phone page's text** lives in the page's own NL/EN table (D5). It is drawn by the phone's browser, not by the firmware's screens, so it is outside `ui-text`'s on-device table. The two language names on the first screen are each shown in their own language.
- **Font:** setup strings stay ASCII-only Dutch, which `ui-text`'s ASCII test already enforces until the Latin-1 font (`candy-redesign`) is present. The child's name may contain accents. It is shown only by features that use the candy font. The setup page in the phone browser has no font limit.

### D13. Grown-ups' re-entry: the picker button and the BOOT button

The chosen set is the picker's gear button plus the physical BOOT button. The 5 s power-on touch hold from the first draft is dropped, because the BOOT button covers the same cases and is easier to explain.

- **Picker button:** a small gear button in the picker's bottom row, next to Back and More.
  - `LV_EVENT_PRESSED` stamps the time, `LV_EVENT_RELEASED` or `PRESS_LOST` clears it, and the picker loop opens the confirm after 3 s held.
  - The picker is a centred modal, so the hold avoids the flaky panel edge that the BOOK grace logic works around.
  - The confirm reads "Settings for grown-ups. The pet will be back in a moment." with Open and Cancel. Open sets the boot intent and restarts.
- **BOOT button (GPIO0):** `pinMode(0, INPUT_PULLUP)` after boot, polled every loop with a 50 ms debounce.
  - The poll runs at the top of `loop()` before the picker's early return, and in the setup-mode loop. So it works on every screen, including while the egg keeps the picker closed and while the pet is away.
  - **3 s held:** a small overlay shows "Release for settings, keep holding to erase (10 s)". It counts down.
  - **Released between 3 and 10 s:** opens the same settings confirm as the picker button. In setup mode it does nothing.
  - **Reaching 10 s:** opens the erase screen at once, without waiting for the release. It reads "Alles wissen?" / "Erase everything?", with a big red "Hold to erase" button and a Cancel button. The erase button must be held for 3 s, with a filling ring. A tap does nothing. 30 s without a touch cancels. Erasing runs the same wipe as the page (D15).
  - **Only after boot:** GPIO0 held low at reset starts the ROM download mode, so the button is never read at power-on. A grown-up who holds BOOT while switching on just gets the bootloader, and a normal restart fixes it. The docs say so.
  - **EN/RST** restarts the board and can't be read by firmware. It plays no part.
- **Settings-mode timeout:** `lastActivity` updates on any HTTP request, touch or BOOT press. The page pings `/ping` every 60 s while visible. After 10 min idle the device restarts into the pet. First-time setup has no timeout, and the backlight dims after 2 min idle.

*Alternatives:*
- A 5 s hold on a screen corner. Rejected: the panel edge is flaky (see the BOOK grace code in `main.cpp`), and `candy-redesign`'s top bar and `grove-and-rooms`' swipes compete for the edges.
- A power-on touch hold. Dropped as redundant with BOOT, and it delayed every boot by a touch check.

### D14. Holidays

- **School holidays:** up to 6 date ranges on the page (Belgium has 5 school holidays a year). They are stored as `breaks[]` in the settings, copied into `s_schedule.breaks`, and checked by `care::inSchool` (D10).
- **Holiday mode:** a checkbox shown only in settings mode, "Send <pet> to grandma's (we're going away)". On Save it sets `holidayPending`.
  - On the next normal boot, after `save::restore`: if the active pet is not an egg, its care state gets the `away` flag through `kind-care-rules`' `Pet::state()/restore()`. Then `save::markDirty()` runs, and `holidayPending` is cleared with one settings write.
  - It runs before the boot catch-up, which then skips the pet because it is at grandma's.
  - Coming home is `kind-care-rules`' `callHome()`, unchanged. This needs no new core API, so it is cheap.

### D15. Factory reset erases the whole NVS partition

- **Wi-Fi persistence:** `syncTime()` and the setup Wi-Fi check call `WiFi.persistent(false)`, so the driver keeps no copy of the credentials.
- **Where:** on the setup page in settings mode, behind a typed confirm word, and through the BOOT button's 10 s hold plus a 3 s on-screen hold (D13), which needs no phone. Both run the same wipe.
- **Reset:** it calls `nvs_flash_erase()` and then `esp_restart()`. Erasing the whole partition clears the settings (`"setup"/"cfg"`), every pet-related namespace and key (`"pet"`, `"life"`, `"play"`, `"grove"`, and any added later), and any copy the Wi-Fi driver kept from older firmware. The next boot finds no settings and opens first-time setup. Then `hatch-and-grow` finds no life records, and every animal starts again as its own egg.
- **Before gifting**, this replaces "erase NVS or press `E`".

### D16. `.env` is a developer seed; `env:gift` has none

- **`tools/load_env.py`** keeps reading `.env`, but emits `SEED_WIFI_SSID`, `SEED_WIFI_PW`, `SEED_TZ`, `SEED_LAT`, `SEED_LON`, plus the optional `SEED_CHILD_NAME`, `SEED_BIRTHDAY` (`YYYY-MM-DD`) and `SEED_LANG`. Existing `.env` key names keep working.
- **When NVS has no settings and seeds exist:**
  - with `SETUP_SKIP=1` in `.env`, the seeds are written as complete settings (`seeded` flag), so development boots straight into the pet;
  - otherwise they only pre-fill the portal fields. The stored-password rules still apply, so the password is never sent to the page.
- **`[env:gift]`** in `platformio.ini` extends `esp32dev`. `load_env.py` sees the env name `gift`, injects nothing and prints a line saying so. New `package.json` scripts:
  - `bun flash:gift` (firmware + filesystem for `env:gift`);
  - `bun erase` (`pio run -t erase`).

  Gifting is `bun erase` then `bun flash:gift`.
- On a `SETUP_SKIP` dev build, a factory reset re-seeds. This is documented. Use the gift build to rehearse the real flow.

### D17. Memory budget for setup mode (estimate; story 1 measures it)

| Step | Change | Free heap (est.) |
|---|---|---|
| boot (measured) | — | ~244 KB |
| settings read + BOOT pin init | −1 KB | ~243 KB |
| LVGL display + 15 KB draw buffer + setup screen (~15 objects, QR) | −20 to −25 KB (the measured scene + display, minus the ball, was ~22 KB) | ~220 KB |
| scan (16 cached results) | −1 KB, plus a transient scan buffer | ~219 KB |
| Wi-Fi AP driver + DHCP server | −55 to −65 KB (the STA driver measured ~57 KB) | ~155–165 KB |
| WebServer + DNSServer + 2 clients' parallel TCP connections and buffers | −15 to −30 KB | **~125–150 KB** |
| page served gzipped from flash in chunks | ~0 (no RAM copy) | — |

- **Expected:** about 110–150 KB free in setup mode. The largest block should stay well above 30 KB, because the 72 KB pose buffer never splits the heap.
- **For comparison:** the normal-mode Wi-Fi peak is about 70 KB free with a 9–14 KB block, which is why the portal never runs there.
- **Gate (story 1):** ≥ 40 KB free and a ≥ 16 KB largest block at every `logHeap` point through join → page → rescan → save → STA check.
- **Flash (estimate):** WebServer + DNSServer about 30–40 KB, the gzipped page about 6–10 KB, `lv_qrcode` about 5 KB, and the sky city table under 1 KB. Check against the build output's app-slot use.

**Measured (story 1, 2026-12-04, DEBUG_KEYS build, board on serial only; `[heap] setup …` lines, free / largest 8-bit block):**

| Point | free | largest |
|---|---|---|
| boot (setup mode entered) | 233,684 | 110,580 |
| Wi-Fi STA up, async scan started | 182,556 | 110,580 |
| LVGL display + language screen | 158,988 | 94,196 |
| scan done (cached) | 161,260 | 94,196 |
| AP up (`ImagiGotchi-XXXX`, WPA2, 2 clients) | 155,176 | 94,196 |
| DNSServer + WebServer started | 148,672 | 94,196 |
| join screen with the Wi-Fi QR | 143,520 | 90,100 |
| rescan (AP+STA, back to AP) | 143,748 (min 138,356) | 90,100 |
| page load, 2 phones connected | _pending (needs a phone; morning check)_ | |

- The gate (≥ 40 KB free, ≥ 16 KB largest) passes with a wide margin at every point measured: about 100 KB of headroom left for the phones' TCP connections.
- Normal boot after the gate (release build): `[heap] setup done` free 76,192 / largest 17,396 (before: 76,808 / 18,420). The settings blob (288 B) is the only new static RAM; the scan cache, servers and screens exist only in setup mode.
- Flash: 1,606,261 B (76.6 % of the 2 MB slot), +64 KB over 1,542,197 B (WebServer, DNSServer, QR, canvas).
- After story 3 (page 17.0 KB raw → 6.6 KB gzip + endpoints): 1,624,605 B (77.5 %), +82.4 KB in all. After FEED + a picker round-trip the pet's largest block is 9,716 B (pet-parts-rig measured ~9.2 KB), so setup adds nothing to that worst case.

## Risks / Trade-offs

- **[A phone doesn't show the sign-in sheet]** (some Android builds stay silent when the network has no internet) → The second QR and the typed address are always on the screen.
- **[A phone drops the AP because it has no internet]** → The page warns: "Stay connected to ImagiGotchi if your phone asks." The Wi-Fi check runs after the AP is gone anyway.
- **[A 5 GHz-only home network]** → The ESP32 is 2.4 GHz only. The scan list shows only what it can join. The page explains this when the network is missing, and the failure screen mentions it.
- **[NVS is not encrypted]** → Someone with the device and a USB cable could read the name, birthdate and Wi-Fi password. This is accepted for a home toy and stated in the docs. Flash encryption is a non-goal (it complicates every reflash).
- **[The child finds the grown-ups button]** → A 3 s hold plus a confirm, and the settings page needs the parent's phone. The worst case is a restart into settings mode that times out back to the pet.
- **[The derived timezone rule is wrong for an unusual zone]** → The JS self-check falls back to Brussels, the advanced field allows a manual rule, and the device shows the local time after the Wi-Fi check so the parent sees it.
- **[The child finds the BOOT button]** → It is on the bare board, often inside the case. Erasing still needs 10 s on BOOT plus a 3 s hold on the screen, and a tap or walking away cancels.
- **[BOOT held during power-on]** → The chip enters the download mode. Nothing is lost, and a normal restart runs the firmware. This is documented.
- **[`kind-care-rules` or `ui-text` APIs differ from the names used here]** → Task 1.1 aligns with what landed before coding. The specs describe behaviour only.
- **[Accented setup text before the candy font]** → Setup strings stay ASCII (D12), under `ui-text`'s ASCII test. Only names need Latin-1.
- **[A seeded dev build defeats factory reset]** → Only with `SETUP_SKIP=1`. Documented. The gift build has no seeds.

## Migration Plan

1. **First flash on an existing dev device** (it has a pet save but no `"setup"` blob):
   - with a `.env` and `SETUP_SKIP=1`: the seeds become the settings, and the pet boots as before;
   - without: first-time setup opens, and after it the existing pet is still there (the pet save is untouched).
2. **Gifting:** `bun erase`, `bun flash:gift`, a full first-time setup on the parent's phone, then hand it over. The egg appears after the restart.
3. **Rollback:** older firmware ignores the `"setup"` namespace and uses its compiled `.env` credentials. No data is lost.

## Open Questions

These can be settled on the device without changing the specs:
- The exact Dutch and English wording of the setup screens and page.
- The list of European cities in the sky table beyond Brussels.
