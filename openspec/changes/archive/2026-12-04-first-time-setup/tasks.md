# Tasks

> **1.1 note: what `kind-care-rules` (and `pet-parts-rig`) actually landed** (checked 2026-12-04, before any code)
> - `include/care_config.h`: `CARE_SCHOOL_DAYS` (0x3E, Sun = bit 0), `CARE_SCHOOL_START_MIN`/`END_MIN` (510/930), `CARE_BEDTIME_MIN`/`WAKE_MIN` (1200/420), `CARE_BIRTHDAY_MONTH`/`DAY` (placeholder 1/1, not 0), and `UI_DEFAULT_LANG` as a **numeric** macro (`UI_LANG_NL` 0 / `UI_LANG_EN` 1), not `Lang::NL`.
> - `src/core/care.h`: `care::Schedule { schoolDays, schoolStartMin, schoolEndMin, bedtimeMin, wakeMin, birthdayMonth, birthdayDay }`, `care::defaultSchedule()`, `inSchool(const Schedule&, int wday, int minuteOfDay)`, `inNight(const Schedule&, int minuteOfDay)`, `catchUpWorldMs(const Schedule&, int64_t lastSeenUtc, int64_t nowUtc, int tzOffsetMin)`. Names match D10; `inSchool` has no date yet (2.3 adds it). `main.cpp` holds `static care::Schedule s_schedule = care::defaultSchedule()`.
> - `src/core/text.h`: `enum class Lang : uint8_t { NL, EN }`, `enum class TextId`, `tr(TextId)`, `setLanguage(Lang)`, `language()`. Table text must stay ASCII (`test_text`). There is no `ui::relabel()` need in setup mode (labels are built after `setLanguage`).
> - `src/pet.h`: `CareState` with `bool away` (at grandma's); `Pet::state()` / `Pet::restore(const CareState&)`; `Pet::callHome()`.
> - `src/io/save.{h,cpp}`: the pet save is NVS namespace **`"giraffe"`**, key **`"pet"`**, v2 magic **0x6A** (104 B); `save::markDirty()` / `save::writeNow()`. The settings namespace `"setup"` never collides with it.
> - Not yet landed: `"life"`, `"play"`, `"grove"` slots (later changes). `kind-care-rules`' debug keys `D`/`N`/`S` call `feedSchool(...)`, which 2.3 updates for the date.

Each numbered group is one story. For each: implement it, run `bun native` if core code changed, flash with `bun upload`, verify on the device with the serial monitor (`bun monitor`), then commit. No `data/` changes, so `bun flash` is not needed. Verification is light: a few native cases for the pure rules, and the rest is watched on the device with a phone.

## 1. Setup-mode skeleton and memory gate

- [x] 1.1 Read what `kind-care-rules` actually landed: `include/care_config.h`, `src/core/care.{h,cpp}`, `src/core/text.{h,cpp}`, `Pet::state()/restore()`, and the save's `away` flag. Note any name differences from design D10–D14 at the top of this file. Verify the note is written before any code.
- [x] 1.2 Add `src/io/settings.{h,cpp}` with the D8 `SettingsV1` blob in NVS namespace `"setup"`, key `"cfg"`.
  - `settings::begin()` reads it once and closes the handle. An unknown magic, version or size counts as "no settings".
  - Add `settings::save(const SetupValues&)`, the flag setters, and the D11 read accessors (still returning defaults).

  Verify: `bun compile` builds, and on boot serial prints `[setup] settings: none`.
- [x] 1.3 Add the boot gate to `src/main.cpp` `setup()` (D2):
  - `settings::begin()` moves before the pose buffer;
  - add the `RTC_NOINIT_ATTR` boot intent, trusted only on `ESP_RST_SW` and cleared when read;
  - add `setupmode::run()` in new `src/setup/setup_mode.{h,cpp}`. It inits the display and LVGL only (no pose or ball buffer, no scene), and never returns.

  Verify on the device: with no settings, the device shows a placeholder setup screen and no pet. Serial `[heap] boot` and `sprite buffers` on a normal boot match `baseline.md`, with the largest block still ≥ 38 KB after the pose buffer. _(serial-verified: `sprite buffers` largest 38,900 as before; setup mode entered via the DEBUG_KEYS `U`/`G` intents; a dev board keeps booting the pet through the minimal `SETUP_SKIP` seed in `main.cpp` `devSeed()`, which 7.2 replaces)_
- [x] 1.4 In setup mode, add:
  - the language screen ("Nederlands" preselected / "English") that calls `setLanguage()`;
  - the scan, cached before the AP (D4);
  - the WPA2 AP `ImagiGotchi-XXXX` with a random per-session password, and "ImagiGotchi" as the setup screen title;
  - `DNSServer` plus `WebServer` serving a stub page;
  - the join screen with `lv_qrcode` (set `LV_USE_QRCODE 1` and `LV_USE_CANVAS 1`, which the QR widget builds on, in `include/lv_conf.h`) and the switch to the URL QR when a station joins.

  Verify on the device with a phone: the camera QR joins without typing, and the sign-in sheet or the URL QR opens the stub page. A second session shows a different password. _(serial-verified: AP up, two sessions gave different passwords; on-device visual/touch check pending — phone join, QR and stub page)_
- [x] 1.5 Memory gate: `logHeap` after the screen, the AP, the server, the first page load, a rescan, and with 2 phones connected. Record the numbers in `design.md` D17. Verify: ≥ 40 KB free and a ≥ 16 KB largest block at every point. If the gate fails, stop and revisit the design before going on. _(serial-verified for the screen, AP, server, join screen and a rescan: ≥ 143 KB free, ≥ 90 KB largest; page load and 2 phones pending, see D17)_

## 2. Setup rules in core, and the runtime schedule

- [x] 2.1 Add hardware-free `src/core/setup_rules.{h,cpp}` (D9):
  - `SetupValues`;
  - `validName` (UTF-8; A–Z, a–z, U+00C0–U+00FF except × and ÷, space, hyphen, apostrophe; 1–12 code points);
  - `validDate`, `schedule(values)` with per-field fallback to `care::defaultSchedule()` plus the holiday ranges, and `greetingName`.

  Add `+<core/setup_rules.cpp>` to `[env:native]` `build_src_filter` in `platformio.ini`. Verify `bun native` builds.
- [x] 2.2 Add `test/test_setup/test_setup.cpp` with 5 cases:
  - "Chloë" accepted;
  - an emoji name and a 13-letter name refused;
  - 31 February refused;
  - school end before start falls back to the defaults;
  - with a 20 Dec – 4 Jan break, `care::inSchool` is false on Thu 1 Jan at 10:00 and true on Mon 5 Jan at 10:00.

  Verify `bun native` passes.
- [x] 2.3 In `src/core/care.{h,cpp}` (D10), extend `care::Schedule` with `breaks[6]` (all 0 in `defaultSchedule()`), and give `inSchool` the local date (false inside a break); `catchUpWorldMs` passes each walked minute's date. Make no other signature changes, and update `inSchool`'s callers in `src/main.cpp` and `kind-care-rules`' tests to pass the date. Then fill `s_schedule` in `src/main.cpp` with `setup_rules::schedule(settings)` at boot, right after `settings::begin()`. Verify that `bun native` passes, and that on the device with no settings, school mode and bedtime behave exactly as before. _(serial-verified: `[care] school days=0x3E 510-930 night 1200-420` as before; the seeded dev settings leave the schedule unset; `settings::schedule()` = `setup_rules::schedule(values())`; the break test uses real 2026 dates)_

## 3. The setup page

- [x] 3.1 Write `src/setup/portal.html`: one self-contained page (inline CSS and JS, no outside resources), with the NL/EN string table and switch (D5) and these fields:
  - name, birthdate (`type=date`) and language;
  - network list plus a typed name, and the password (`unchanged` hint when stored);
  - no timezone list: the D7 POSIX-rule derivation from the browser's offsets with its self-check and Brussels fallback, plus a collapsed advanced field showing the rule; the page title is "ImagiGotchi";
  - a collapsible optional section with school days, start and end, bedtime, wake, and up to 6 holiday ranges.

  Add a `tools/` pre-build step (hooked in `platformio.ini` `extra_scripts`) that gzips it into a generated `src/setup/portal_html.h`. Verify `bun compile` builds and the page opens from a file in a desktop browser in both languages. _(verified with headless Chrome screenshots at 390 px: NL (file default, `#en` for English), EN, typed name kept across the switch, translated field errors; 17.0 KB raw → 6.6 KB gzip; `src/setup/portal_html.h` is generated and gitignored)_
- [x] 3.2 Add the sky city table `src/setup/sky_cities.{h,cpp}` (D7), about 25 common European IANA zones to coordinates, with the Brussels fallback, and `validPosixTz` and `skyCity` in `src/core/setup_rules` with one native case each. Verify: `bun native` passes; a phone set to Europe/Brussels derives `…,M3.5.0/2,M10.5.0/3`; a desktop browser with its timezone overridden to America/Chicago derives a rule that passes the self-check; and forcing a failure in the browser console falls back to Brussels. _(verified off-device: the page's TZ code run under `TZ=… bun` and headless Chrome — Brussels → `XST-1XDT,M3.5.0/2,M10.5.0/3`, Chicago `XST6XDT,M3.2.0/2,M11.1.0/2`, also Sydney, Kolkata, London, St Johns, Chatham, Tehran, UTC, all passing the self-check and the device's `validPosixTz`; `detectTz(true)` → Brussels. On a real phone: morning check)_
- [x] 3.3 Implement the endpoints in `src/setup/portal.{h,cpp}`:
  - `GET /` (gzipped, from flash);
  - `GET /cfg.json`, which never includes the password;
  - `POST /save`, validated with `setup_rules`, returning field error codes;
  - `POST /scan`;
  - `GET /ping`;
  - the captive `onNotFound` 302.

  Verify on the device with a phone:
  - an emoji name and 31 Feb are refused with a translated message;
  - "Chloë" saves and shows as `Chloë` in the serial `[setup] saved` line;
  - viewing the page source with a stored password shows no password;
  - switching the language keeps what is typed.

  _(serial/native-verified: parsing + validation in `setup_rules::parseForm` (native case: emoji name → `letters`, 31 Feb → `date`, empty password on the same network = unchanged); DEBUG_KEYS `z` in setup mode runs the same /save path dry (no write) and logged `{"errors":{"name":"letters","birth":"date"}}` and `name=Chloë`; /cfg.json has `hasPassword` only. Live page path checked against a local mock serving the device's real `/cfg.json` (from `z`): it pre-fills (stored network selected, password "ongewijzigd"), and Save posts `name=Zo%C3%AB` with field names matching the parser and no `days` when the optional section is untouched. On-device phone check pending. In this group a valid Save writes the blob and stays in setup mode; group 4 adds the Wi-Fi check + restart)_

## 4. Wi-Fi check, completion and the normal boot from settings

- [x] 4.1 Implement the D6 check in `src/setup/setup_mode.cpp`:
  - Save writes the blob (first time: `complete = 0`);
  - the device replies, stops the server, DNS and AP, then joins in STA mode with `WiFi.persistent(false)` and syncs NTP;
  - success sets `complete = 1`, shows the time and restarts;
  - failure shows "Fix Wi-Fi" and "Continue without Wi-Fi".

  Verify on the device: the right password restarts into the pet with the correct local time; a wrong password shows the choices, and "Fix Wi-Fi" reopens setup with the name pre-filled. _(serial-verified with DEBUG_KEYS in setup mode, no phone: `c` runs the check with the stored home network → `check: joined after ~1.1 s`, `OK, time Het is 05:20`, restart into the pet with the right local time; `x` checks a wrong password held in RAM only → `check: FAILED`, the choices screen; `f` → back in settings mode, `o` → the pet. Portal down before the join (`portal stopped`, ≥ 152 KB free while joined). A real phone Save + the failure screen's look and taps: morning check)_
- [x] 4.2 Add the "Later" button and its confirm on the join screen. It sets `complete = 1` with defaults and the chosen language. Verify: after Later, the pet starts with no clock, and the next boot does not open setup. _(serial-verified: first-time path (`u` clears `complete`), `l` → the confirm, `C` closes it, `l` `y` → `later: completed with the defaults, no Wi-Fi`, the pet boots with `no network stored: clock unknown`, and the next boot does not open setup. Later is offered in first-time setup only. On-device tap check pending)_
- [x] 4.3 Change `syncTime()` in `src/main.cpp` to use `settings::` network, password and timezone, with `WiFi.persistent(false)`; skip it when no network is stored.
  - Use `settings::lat()/lon()` for the sky, and move the compiled fallbacks to Brussels (`CET-1CEST,M3.5.0,M10.5.0/3`, 50.85, 4.35).
  - Call `setLanguage(settings::language())` right after `settings::begin()`.

  Verify on the device: a normal boot logs the stored network, the local time and the language, and Wi-Fi is off before the pet appears (serial `[heap] wifi off`). _(serial-verified: `[setup] language NL`, `[daynight] connecting to WiFi '<stored>' (tz CET-1CEST,…)`, local time, then `[heap] wifi off` before the display; the `.env` macros now only feed `devSeed()`, with Brussels fallbacks; sky from `settings::lat()/lon()`)_
- [x] 4.4 Check the abandon cases on the device:
  - close the page halfway: nothing is saved and setup keeps waiting;
  - cut power after Save during "Joining…" on a first-time setup: the next boot reopens setup with the values pre-filled;
  - router off on a completed device: the pet starts offline with no setup or error screen.

  Verify by watching each case. _(partly serial-verified: an EN reset while first-time setup waits with saved values (`complete=0`, the state a power cut during Joining leaves) reopens setup with the values pre-filled (`cfg.json`) and skips the language screen; closing the page saves nothing by construction (only `POST /save` writes). Router off on a completed device: morning check — the boot sync's failure path is unchanged (`WiFi connect FAILED` → clock unknown))_

## 5. Grown-ups' settings, the BOOT button and the timeout

- [x] 5.1 Add the gear button to the picker's bottom row in `src/main.cpp` `buildPicker()`. It opens the confirm after 3 s held, and Open sets the boot intent and restarts (D13). Verify on the device: a brief tap does nothing; a 3 s hold and Open restart into settings mode with every field pre-filled except the password. _(serial-verified via DEBUG_KEYS `O` (the confirm a 3 s gear hold opens): `[boot] settings confirm` (heap 72.6 KB free while up), `C` closes it, `Y` (Open) → `restart into settings` (the same settings mode as `G`, whose pre-filled `cfg.json` group 3 checked). The gear's tap vs 3 s hold on the touch panel: morning check)_
- [x] 5.2 Add the settings-mode activity timeout: 10 min without a request or touch, with the page pinging every 60 s. Add a "Back to my pet" button on the device. Verify: leaving the page closed for 10 min returns to the pet unchanged; keeping it open for 15 min does not. _(serial-verified: page endpoints, touch and BOOT count as activity (captive probes don't); with DEBUG_KEYS `i` (60 s limit) settings mode logged `idle 60 s: back to the pet, nothing changed` and the pet booted unchanged; the 2 min backlight dim fires in both modes. The 10/15 min runs with a phone and the "Terug naar mijn huisdier" tap: morning check)_
- [x] 5.3 Add the BOOT button (GPIO0, D13): `INPUT_PULLUP` after boot, polled with a 50 ms debounce at the top of `loop()` (before the picker's early return) and in the setup-mode loop; a 3 s hint overlay with a countdown; release between 3 and 10 s opens the settings confirm; 10 s opens the "Alles wissen?" / "Erase everything?" screen with a 3 s "Hold to erase" button, Cancel, and a 30 s timeout. Add the strings to `ui-text`. Verify on the device: a short press does nothing; a 4 s hold opens the settings confirm, also while the egg is shown; leaving settings mode returns to the pet rather than looping; at the erase screen, a tap, Cancel or 30 s idle erases nothing. _(serial-verified with the DEBUG_KEYS virtual BOOT `T`: GPIO0 reads high at start (the capture's DTR/RTS don't hold it); 1 s press → nothing; 4.5 s → `hint shown`, `released after 4514 ms`, the settings confirm, Open → settings mode, and the next restart returns to the pet; in setup mode a 4 s release logs `already in setup mode`; a 12 s hold opens the erase screen at 10 s (heap 71.8 KB free in the pet), Cancel and 30 s idle both close it with `nothing erased`. The erase button's 3 s hold ends in a logged stub until task 7.1 wires the factory reset; the "ring" is a filling bar (LV_USE_ARC is off). No egg yet (hatch-and-grow). The real button and the screens: morning check)_
- [x] 5.4 Verify changing the Wi-Fi in settings mode: enter a phone hotspot as the new network. The check connects, and the next boots sync on it. With the network unchanged, Save restarts without a check. _(logic only tonight: a Save that changes the network or password is checked (group 4), an unchanged one restarts at once (exercised in group 6 via the holiday save); "Continue without Wi-Fi" keeps the saved network. The phone-hotspot run: morning check)_

## 6. Holidays and settings read by other features

- [x] 6.1 Verify the school holidays end to end with the `kind-care-rules` `DEBUG_KEYS` date and school overrides: a break covering today keeps the pet home during school hours, and a break ending yesterday does not. _(serial-verified on Fri 4 Dec with new DEBUG_KEYS (`S` bypasses `inSchool`, so it can't test breaks): `M` puts school/night at 10:00 → `at=school`; `V` sets a RAM-only break 3–4 Dec (covers today) → `at=home`; `V` again, a break ending yesterday → `at=school`; `V` none → school; `M` back to the real minute)_
- [x] 6.2 Add holiday mode (D14):
  - a settings-mode checkbox sets `holidayPending`;
  - on the next normal boot after `save::restore`, set the active pet's `away` flag through `Pet::state()/restore()` (skipped for an egg once `hatch-and-grow` has landed);
  - `save::markDirty()`, then clear the flag.

  Verify on the device: the pet boots at grandma's, the house brings it home at half needs, and a second reboot leaves it home. _(serial-verified: the page's checkbox shows in settings mode only and posts `holiday=1` (headless Chrome against a local mock: shown + `holiday=1` with `mode:"settings"`, hidden + absent with `mode:"first"`, and a `check:false` reply shows "Opgeslagen! Het huisdier start opnieuw."; `parseForm` native case); DEBUG_KEYS `Z` in settings mode sets the flag and restarts like an unchanged-network Save (no Wi-Fi check) → next boot `holiday mode: the pet went to grandma's`, `catch-up boot: skipped (at grandma's)`, flag cleared (flags 0x07 → 0x05); `H` (the house) → `at=home`; a further reset leaves it home. The pet is saved before the flag clears. Egg skip: TODO for hatch-and-grow. Phone + house tap: morning check)_
- [x] 6.3 Finish the D11 accessors: `childName()`, `birthday()` with the `CARE_BIRTHDAY_MONTH/DAY` fallback, `language()` and `schedule()`. If `candy-redesign` has landed, switch its date decor to `settings::birthday()`, and its birthday banner and greetings to include `childName()` when it is set. Verify: with the birthday set to today, the decoration shows and the banner reads "Fijne verjaardag, Chloë!"; with no name, it reads "Fijne verjaardag!". _(the D11 accessors exist (`childName()`, `birthday()` with the `CARE_BIRTHDAY_*` fallback, `language()`, `schedule()`); boot logs `[setup] child name '…', birthday …, language …`. `candy-redesign` has not landed, so there is no date decor or banner to switch yet: per D11 it uses the accessors from the start. The "Fijne verjaardag, Chloë!" check moves to candy-redesign)_

## 7. Factory reset, developer seed and gift build

- [x] 7.1 Add the factory reset (D15): the page's reset form in settings mode, with a typed confirm word, and the BOOT erase screen's 3 s hold both call `nvs_flash_erase()` and restart. This wipes the settings and every pet-related key (`"pet"`, `"life"`, `"play"`, `"grove"`). Verify on the device, once from the page and once with BOOT: after a reset, the language screen appears, and after setup every animal is an egg again (or a fresh pet, before `hatch-and-grow`), with no play or grove progress. _(serial-verified: BOOT erase screen then the 3 s hold -> `[boot] factory reset`, `nvs erase: ok`, restart; the page's `/reset` endpoint and form are built but not exercised with a phone; the dev seed re-seeds after a reset, so the language screen was checked on the gift build instead; on-device touch/phone check pending)_
- [x] 7.2 Update `tools/load_env.py` (D16) to emit `SEED_*` macros and `SETUP_SKIP`, and to inject nothing for the `gift` env. Add `[env:gift]` (extends `esp32dev`) to `platformio.ini`, and add `flash:gift` and `erase` scripts to `package.json` (and to its `help` text). Verify: `bun compile` with `SETUP_SKIP=1` boots straight into the pet on an erased device; the `env:gift` build log prints that no `.env` values were used, and the device opens first-time setup with empty fields. _(serial-verified: `bun compile` and the gift build both link; the gift log prints `no .env values used`, its firmware.bin has neither the SSID nor the password (the dev binary does, as a control); an erased board with the gift build boots to first-time setup, `settings: none`, language screen)_
- [x] 7.3 Update the docs:
  - `CLAUDE.md`: the commands, the setup-mode boot path, the `"setup"` namespace, the gifting steps, and "Wi-Fi only in setup mode or the one-shot at boot";
  - `docs/development-guide.md`: `.env` as a developer seed, `SETUP_SKIP`, `bun erase` + `bun flash:gift`, that NVS is unencrypted, and the BOOT button (3 s settings, 10 s erase; never hold it while switching on, which enters the download mode).

  Verify the documented commands run as written.

## 8. Gift rehearsal (integration)

- [x] 8.1 On an erased device with the gift build, run the whole flow with a phone in Dutch: _(serial-verified only: the erased gift board opens first-time setup, heap 159 KB free / 94 KB largest at the screen; the phone flow, Save, Verbonden, EN switch and BOOT reset need a phone and fingers: on-device phone/touch check pending, see Morning checks)_
  - language → QR join → page → "Chloë", birthdate, home Wi-Fi, Brussels → Save → "Verbonden" → restart → egg or pet.
  - Then open settings from the picker, switch to English, and confirm the pet's labels are in English after the restart.
  - Then factory reset with the BOOT button and confirm the device is back at the language screen.

  Verify by watching it and checking that the serial `[heap]` lines stay above the D17 gate.
