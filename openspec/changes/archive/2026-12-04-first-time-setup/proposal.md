# Proposal

## Why

The pet is a gift. Today the home Wi-Fi, the timezone and the location are baked into the firmware from a developer's `.env` file. The child's name and birthday don't exist at all. `kind-care-rules` compiles in school times, bedtime and the birthday. A parent can't change any of this without a laptop and a rebuild.

The gift moment should be: a grown-up sets the device up once with a phone, then hands it over, and the child meets the egg. This change also absorbs the "grown-ups' settings page" idea: school times, bedtime, school holidays and the birthday, changeable later without reflashing.

## What Changes

- **Setup mode on first boot.** With no completed settings, the device boots into a separate setup mode instead of the pet. It asks for the language first: Nederlands (default) or English.
- **Phone setup through a captive portal.** The device opens its own Wi-Fi access point, `ImagiGotchi-XXXX`, protected by a fresh random password. The setup screen and page carry the product name, ImagiGotchi. The screen shows a QR code that joins it and short instructions in the chosen language. The phone opens a small setup page served by the device. The page asks for:
  - the child's name (Dutch letters such as ë é ï ö ü allowed, e.g. "Chloë");
  - the child's birthdate;
  - the home Wi-Fi, picked from a scan list or typed, plus its password;
  - no timezone question: the timezone and its summer-time rule are detected from the phone's browser for any zone, with Europe/Brussels as the fallback and a small advanced override field;
  - optionally, school days and times, bedtime and wake time, and school-holiday dates, pre-filled with the compiled defaults.

  The page is bilingual and follows the chosen language, and the parent can switch it.
- **Wi-Fi checked on the device.** After Save, the device closes the portal, joins the home Wi-Fi and syncs the time. Then it restarts into the pet, and the egg appears (`hatch-and-grow`). If the join fails, the screen offers "Fix Wi-Fi" or "Continue without Wi-Fi".
- **Wi-Fi stays a one-shot.** Outside setup mode, Wi-Fi is used once at boot to sync the time, exactly as today, but with the stored network and timezone. The access point, web server and DNS server run only in setup mode.
- **Grown-ups' settings later.** A small grown-ups button in the species picker opens a confirm screen after a 3 s hold. It restarts into setup mode with every field pre-filled. This is also how the parent changes the home Wi-Fi. Holding the board's BOOT button for 3 s does the same from any screen, including while the egg is shown. Settings mode times out back to the pet if nobody uses it.
- **Holidays.** School-holiday dates turn school mode off for that range. A one-shot "holiday mode" option sends the pet to grandma's on purpose. The child calls it home with the house button.
- **Settings override the compiled defaults.** `kind-care-rules`' `include/care_config.h` stays as the fallback. Other changes get the child's name, birthday and language from small read-only accessors.
- **Factory reset.** It is available on the settings page, and without a phone by holding BOOT for 10 s and then holding an on-screen erase button for 3 s ("Alles wissen?"). It erases all saved data, including every pet-related save (care, life stages, play, grove) and the Wi-Fi credentials. The device boots into first-time setup, and every animal is an egg again.
- **Privacy.** The name, birthdate and Wi-Fi password stay on the device. Nothing goes to a cloud service. The only outside traffic is the NTP time request.
- **`.env` becomes a developer seed only.** A developer build may pre-fill or skip setup from `.env`. A separate gift build ignores `.env` credentials, so no developer data ships on the gift.

## Capabilities

### New Capabilities
- `device-setup`: getting the device ready for a family and keeping it configurable. It covers:
  - first-boot setup mode, language choice and the phone portal;
  - the stored settings (child's name, birthdate, home Wi-Fi, timezone, language, school schedule, school holidays, bedtime);
  - the Wi-Fi check and the one-shot boot sync with stored settings;
  - the grown-ups' re-entry, holiday mode and factory reset;
  - privacy, and how the settings override the compiled defaults and are read by other features.

### Modified Capabilities
None. The new picker button, the BOOT button, and the use of settings by the care schedule, greetings and the birthday decoration are ADDED requirements in `device-setup`. This avoids editing requirement blocks that unarchived changes own (`care-rules`, `life-stages`, `ui-theme`, `visual-feedback`, `ui-text`) or already modify (`touch-controls`).

## Impact

**Depends on `kind-care-rules` (change 3):**
- `include/care_config.h`, the defaults this change overrides;
- the schedule functions in `src/core/care.{h,cpp}`. They gain a runtime schedule argument (default: `care_config.h`), with no rule change;
- the at-grandma's state and its saved `away` flag, set by holiday mode;
- the clock-unknown fallback, used when Wi-Fi fails;
- its `ui-text` capability (EN + NL string table, compiled default NL, runtime `setLanguage()`). This change stores the chosen language and selects it at boot, and adds the setup screens' strings to the table.

**Works with `hatch-and-grow` (change 5):** setup completes before the first normal boot, so the egg appears right after setup without any change to its boot order. Factory reset replaces its "erase NVS before gifting" step. The child's name here is not the pet's name; the pet is still named on the egg's keyboard.

**Read by `candy-redesign` (change 4):**
- the birthday decoration reads the birthday accessor instead of `CARE_BIRTHDAY_MONTH/DAY`;
- the birthday banner and greetings use the child's name ("Fijne verjaardag, Chloë!");
- accented names need its Latin-1 font (Fredoka `0xC0–0xFF`). Before it lands, the built-in Montserrat font has no accented glyphs.

**Order:** after `kind-care-rules`, and before or together with `hatch-and-grow`, so the gift flow is setup → egg. It does not need `pet-parts-rig`.

**Code:**
- new `src/io/settings.{h,cpp}` (NVS namespace `"setup"`, versioned blob, read-only accessors);
- new hardware-free `src/core/setup_rules.{h,cpp}` (validation and fallbacks, a few `bun native` tests);
- new `src/setup/` (setup-mode boot, access point, portal page in flash, setup screens);
- `src/main.cpp` (boot-mode switch, `syncTime()` from settings, picker button, BOOT button (GPIO0) holds, holiday mode);
- `include/lv_conf.h` (`LV_USE_QRCODE`);
- `tools/load_env.py` and `platformio.ini` (developer seed, `env:gift`);
- `package.json` scripts;
- docs: `CLAUDE.md` and `docs/development-guide.md`.

**Non-goals:**
- Typing Wi-Fi details on the device's touch keyboard, BLE provisioning, or setup with no phone.
- Running the portal next to the pet, background Wi-Fi, NTP retries, OTA updates, or any cloud or remote access.
- Renaming the pet (`hatch-and-grow`). The pet's name keyboard is separate from the child's name.
- Theming the setup screens (`candy-redesign`) and the string table itself (`ui-text`).
- A holiday calendar from the internet. School holidays are dates the parent enters.
- Precise location. The sky's latitude and longitude come from a small table of European zones (Brussels otherwise). Browser geolocation is not used.
- Encrypting the NVS flash (accepted by the user for a home toy).
