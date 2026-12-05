# device-setup Specification

## Purpose

Gets the device ready for a family with a phone: the child's name and birthday, the home Wi-Fi, timezone, language and school and bedtime schedule. It keeps these settings changeable by a grown-up later, private to the device, and readable by the rest of the firmware.

## Requirements

### Requirement: First boot opens setup mode
When the device has no completed settings, it SHALL boot into setup mode instead of the pet. No pet, egg or care timer SHALL run in setup mode. Setup mode SHALL be a separate boot path: the pet starts only after a restart.

#### Scenario: Brand-new device
- **WHEN** the device is powered on for the first time, or after a factory reset
- **THEN** the setup screen is shown, and no pet or egg is drawn

#### Scenario: Completed settings
- **WHEN** the device boots with completed settings and no request to open settings
- **THEN** it boots straight into the pet, as it does today

### Requirement: Language is chosen first
The first setup screen SHALL ask for the language, with two choices: Nederlands and English. Nederlands SHALL be preselected. Every following setup screen and the setup page SHALL use the chosen language.

#### Scenario: Default language
- **WHEN** the grown-up taps Next on the language screen without changing the choice
- **THEN** the instructions and the setup page are in Dutch

#### Scenario: English chosen
- **WHEN** the grown-up taps English
- **THEN** the instructions on the screen and the setup page are in English

### Requirement: Protected setup access point
In setup mode, the device SHALL open its own Wi-Fi access point named "ImagiGotchi-" plus a 4-character device code, protected by a random password made for this setup session. The screen, titled ImagiGotchi, SHALL show the network name, the password, and a QR code that joins it, with short numbered instructions.

#### Scenario: Join by camera
- **WHEN** the grown-up scans the screen's QR code with a phone camera and accepts
- **THEN** the phone joins the device's network without typing the password

#### Scenario: Network name
- **WHEN** a phone lists nearby Wi-Fi networks while the device is in setup mode
- **THEN** it shows a network such as "ImagiGotchi-1A2B", matching the name on the screen

#### Scenario: New password each session
- **WHEN** setup mode is opened twice
- **THEN** the two sessions show different access point passwords

### Requirement: Setup page opens on the phone
A phone on the setup network SHALL be led to the setup page. The phone's sign-in notice SHALL open it, and any web address SHALL lead to it. Once a phone has joined, the screen SHALL switch to the page's address and a QR code for it.

#### Scenario: Sign-in notice
- **WHEN** a phone joins the setup network and shows its "sign in to network" notice
- **THEN** tapping the notice opens the setup page

#### Scenario: Notice does not appear
- **WHEN** no notice appears and the grown-up scans the second QR code or types the shown address
- **THEN** the setup page opens

### Requirement: Setup page works without internet
The setup page SHALL be served entirely by the device. It SHALL need no internet connection, outside files or app install.

#### Scenario: Phone has no mobile data
- **WHEN** a phone with mobile data off opens the setup page
- **THEN** the whole page loads and works

### Requirement: Setup page fields
The setup page SHALL ask for the child's name and birthdate, the home Wi-Fi network and password, the timezone and the language. An optional section SHALL hold school days, school start and end times, bedtime, wake time and school-holiday dates, pre-filled with the current values or the compiled defaults.

#### Scenario: Optional section untouched
- **WHEN** the grown-up fills in only the required fields and saves
- **THEN** the school and bedtime schedule stay at the compiled defaults (Mon–Fri 08:30–15:30, bedtime 20:00, wake 07:00)

#### Scenario: Schedule changed
- **WHEN** the grown-up sets school to 08:15–15:45 and bedtime to 20:30 and saves
- **THEN** after the restart, school mode and bedtime follow the new times

### Requirement: Bilingual setup page
The setup page SHALL be available in Dutch and English. It SHALL open in the language chosen on the device, and a switch on the page SHALL change its language without losing what is typed. The language saved SHALL be the one selected on the page.

#### Scenario: Switch while typing
- **WHEN** the grown-up has typed a name and switches the page from Nederlands to English
- **THEN** the labels change to English, and the typed name stays

### Requirement: Child's name accepts Dutch letters
The child's name SHALL accept letters including the accented Latin letters used in Dutch and French (for example ë é è ï ö ü), plus spaces, hyphens and apostrophes. It SHALL be 1 to 12 characters long and stored as UTF-8. Other characters SHALL be refused with a message.

#### Scenario: Name with diaeresis
- **WHEN** the name "Chloë" is saved
- **THEN** it is stored and read back as "Chloë"

#### Scenario: Emoji refused
- **WHEN** a name containing an emoji is entered
- **THEN** the page refuses it and asks for letters only, and nothing is saved

### Requirement: Invalid input never breaks the device
The device SHALL check every value it receives. A missing or invalid required field SHALL be refused on the page with a message. An invalid optional schedule value SHALL fall back to its compiled default.

#### Scenario: Impossible birthdate
- **WHEN** the device receives the birthdate 31 February
- **THEN** it refuses the save and the page asks for a valid date

#### Scenario: School ends before it starts
- **WHEN** the school end time is earlier than the start time
- **THEN** the compiled school times are used

### Requirement: Home Wi-Fi from a scan list
The setup page SHALL list the Wi-Fi networks the device found, strongest first. It SHALL also allow typing a network name for a hidden network. For a new or changed network, an empty password SHALL be accepted only for an open network.

#### Scenario: Pick from the list
- **WHEN** the grown-up picks their network from the list and types its password
- **THEN** that network and password are saved

#### Scenario: Hidden network
- **WHEN** the home network is hidden and the grown-up types its name
- **THEN** the typed name is saved and used to join

### Requirement: Timezone taken from the phone
The timezone, including its summer-time rule, SHALL be taken automatically from the phone's browser for any zone, with no list to choose from. When detection fails, Europe/Brussels SHALL be used. A small advanced field SHALL let a grown-up see and override the detected rule.

#### Scenario: Belgian phone
- **WHEN** the phone's timezone is Europe/Brussels
- **THEN** after setup the device shows local Belgian time, including summer time

#### Scenario: Zone far away
- **WHEN** the phone's timezone is America/Chicago
- **THEN** after setup the device shows Chicago local time, including its summer time

#### Scenario: Detection fails
- **WHEN** the browser reports no usable timezone
- **THEN** Europe/Brussels is used, and the advanced field shows it

### Requirement: Sky follows the home region
The sky's sunrise and sunset SHALL be computed for a city matching the detected timezone when it is a common European zone. Otherwise they SHALL use Brussels. No location permission SHALL be asked from the phone.

#### Scenario: Amsterdam phone
- **WHEN** the phone's timezone is Europe/Amsterdam
- **THEN** sunrise and sunset follow Amsterdam

#### Scenario: Zone without a city
- **WHEN** the phone's timezone has no city in the device's list
- **THEN** the local time follows that zone, and sunrise and sunset follow Brussels

### Requirement: Wi-Fi is checked on the device after saving
After a first-time Save, or any Save that changes the network or password, the page SHALL tell the grown-up to look at the device. The device SHALL then close its access point, join the home Wi-Fi and sync the time. On success it SHALL restart into the pet. On failure it SHALL offer "Fix Wi-Fi" and "Continue without Wi-Fi". Other saves SHALL restart at once.

#### Scenario: Right password
- **WHEN** the saved network and password are correct
- **THEN** the screen confirms the connection and the local time, and the device restarts into the pet

#### Scenario: Wrong password, fix it
- **WHEN** the join fails and the grown-up taps "Fix Wi-Fi"
- **THEN** setup mode reopens with a new access point password, and every field except the Wi-Fi password is pre-filled

#### Scenario: Continue without Wi-Fi
- **WHEN** the join fails and the grown-up taps "Continue without Wi-Fi"
- **THEN** the settings are completed as saved, and the pet starts with no clock

### Requirement: The egg appears right after setup
When first-time setup completes, the first normal boot SHALL be the pet's first start. On a device with no pet save, the active animal SHALL be shown as its egg.

#### Scenario: Gift moment
- **WHEN** a parent completes setup on a factory-fresh device
- **THEN** the device restarts and the egg appears, with the clock set

### Requirement: Setup can be postponed
The setup screen SHALL offer a "Later" choice. After a confirm, setup SHALL be marked complete with compiled defaults and no Wi-Fi. The grown-ups' settings SHALL remain available to finish later.

#### Scenario: No phone at hand
- **WHEN** the grown-up taps Later and confirms
- **THEN** the pet starts without a clock, and on the next boot setup mode does not open by itself

### Requirement: Abandoned setup harms nothing
Settings SHALL be saved only by a complete Save on the setup page. Leaving the page, losing the phone connection, or a power cut before Save SHALL leave the stored settings as they were. A power cut after Save but before the Wi-Fi check SHALL reopen setup with the saved values pre-filled.

#### Scenario: Phone walks away
- **WHEN** the grown-up fills half the page and closes the browser
- **THEN** nothing is saved, and setup mode keeps waiting

#### Scenario: Power cut during the Wi-Fi check
- **WHEN** the battery runs flat after Save, during the Wi-Fi check, on a first-time setup
- **THEN** the next boot opens setup mode with the saved name, birthdate and network pre-filled

### Requirement: One-shot Wi-Fi from stored settings
Outside setup mode, the device SHALL use Wi-Fi only once at each boot: it joins the stored network, syncs the time with the stored timezone, then turns Wi-Fi off. The nightly time-check restart is such a boot, and so is the clock retry: when a boot could not get the time, has no kept clock and a network is stored, a quiet restart tries again after 1 h, 2 h, 4 h and then every 8 h. Wi-Fi SHALL be used only at a power-up, the nightly time check and these retries. A failed sync after a restart SHALL keep the clock the device already had (see "Pet works when Wi-Fi fails later"). The setup access point, web server and DNS server SHALL never run outside setup mode.

#### Scenario: Normal boot
- **WHEN** the device boots with completed settings
- **THEN** it joins the stored network, sets local time with the stored timezone, and Wi-Fi is off before the pet appears

#### Scenario: Nightly time check
- **WHEN** the device restarts for its nightly time check
- **THEN** it joins the stored network, syncs the time and turns Wi-Fi off, with the screen dark throughout

#### Scenario: Nightly check without network
- **WHEN** the nightly time check cannot join the network
- **THEN** the device keeps its current clock and does not fall back to the clock-unknown rules

#### Scenario: No portal while playing
- **WHEN** the pet is running
- **THEN** no setup network is visible to nearby phones

### Requirement: Pet works when Wi-Fi fails later
If the boot join or time sync fails after setup is complete, the pet SHALL start normally under the clock-unknown rules, unless the device kept a clock across a restart (the nightly time check, a settings restart or a crash) that this device synced before and that is still plausible: that clock SHALL stay in use. A power-up has no kept clock. The failure SHALL NOT reopen setup or show an error to the child.

#### Scenario: Router off
- **WHEN** the home router is off at boot
- **THEN** the pet starts within the usual boot time with no clock, and no setup or error screen appears

#### Scenario: Router off at the nightly check
- **WHEN** the home router is off during the nightly time-check restart
- **THEN** the device keeps the clock it had, and school and night keep working

#### Scenario: Router off after a restart
- **WHEN** the device restarts after a crash or from settings while the home router is off
- **THEN** it keeps the clock it had before the restart, and school and night keep working

### Requirement: Grown-ups' settings button
The species picker SHALL show a small grown-ups button. Only a hold of 3 s on it SHALL open a confirm screen. Confirming SHALL restart the device into setup mode with every field pre-filled, except the Wi-Fi password, which stays unchanged unless retyped. Cancel SHALL return to the picker.

#### Scenario: Child taps it
- **WHEN** the child taps the grown-ups button briefly
- **THEN** nothing happens

#### Scenario: Parent opens settings
- **WHEN** a grown-up holds the button for 3 s and confirms
- **THEN** the device restarts into setup mode with the current name, birthdate, network, timezone, language and schedule shown

### Requirement: BOOT button opens settings
While the firmware runs, holding the board's BOOT button for 3 s SHALL show a hint. Releasing it before 10 s SHALL open the same settings confirm screen as the picker button. This SHALL work on any screen, including while the egg keeps the picker closed.

#### Scenario: Settings while the egg is shown
- **WHEN** the egg is shown and a grown-up holds BOOT for 4 s and releases it
- **THEN** the settings confirm screen appears

#### Scenario: Short press
- **WHEN** BOOT is pressed for less than 3 s
- **THEN** nothing happens

### Requirement: BOOT button factory reset
While the firmware runs, holding BOOT for 10 s SHALL open an "Alles wissen?" / "Erase everything?" screen. Erasing SHALL need a second deliberate step, holding a big erase button for 3 s. A Cancel button and 30 s without a touch SHALL cancel. It SHALL NOT need a phone.

#### Scenario: Phone-less reset
- **WHEN** a grown-up holds BOOT for 10 s, then holds the erase button for 3 s
- **THEN** the device erases everything and restarts into the language screen

#### Scenario: Walked away
- **WHEN** the erase screen is shown and nobody touches it for 30 s
- **THEN** it closes and nothing is erased

#### Scenario: Erase button tapped
- **WHEN** the erase button is only tapped
- **THEN** nothing is erased

### Requirement: Changing the home Wi-Fi
In settings mode, the grown-up SHALL be able to change only the home network and password and save. The Wi-Fi check SHALL then run as in first-time setup. "Continue without Wi-Fi" SHALL keep the new network for later boots.

#### Scenario: New router
- **WHEN** the family's network changes and a grown-up enters the new one in settings
- **THEN** the device confirms the connection, and every later boot syncs the time on the new network

### Requirement: Settings mode times out
Settings mode opened from the pet SHALL return to the pet without changes after 10 min with no activity: no setup page open and no touch. It SHALL also return at once when "Back to my pet" is tapped on the device. First-time setup SHALL NOT time out.

#### Scenario: Forgotten settings mode
- **WHEN** settings mode is opened and nobody opens the page or touches the screen for 10 min
- **THEN** the device restarts into the pet with the settings unchanged

#### Scenario: Slow typing is not cut off
- **WHEN** a grown-up keeps the setup page open and takes 15 min to fill it in
- **THEN** settings mode stays open and the Save works

### Requirement: Settings restart cleanly into the pet
Leaving settings mode SHALL always be a restart into the pet. The pet's care state SHALL be restored as saved before settings opened. Time spent in settings mode SHALL count like time switched off, under the normal boot catch-up.

#### Scenario: Pet after a settings change
- **WHEN** a grown-up changes bedtime in settings and the device restarts
- **THEN** the same animal is shown with the needs it had before settings opened

### Requirement: School holidays
The grown-up SHALL be able to enter school-holiday date ranges. On a date inside a range, school mode SHALL be off all day. Outside all ranges, the school days and times apply.

#### Scenario: Christmas break
- **WHEN** a holiday range is 20 December to 4 January, and it is Monday 22 December at 10:00
- **THEN** the pet is at home, not at school

#### Scenario: Back to school
- **WHEN** it is Monday 5 January at 10:00 in the same setup
- **THEN** school mode applies

### Requirement: Holiday mode sends the pet to grandma's
In settings mode, a one-shot "holiday mode" option SHALL be offered. When saved with it ticked, the active pet SHALL be at grandma's on the next boot, exactly as if it had gone there by itself, and the option SHALL clear. The child SHALL bring it home with the house action.

#### Scenario: Family trip
- **WHEN** the parent saves settings with holiday mode ticked before a trip
- **THEN** the device restarts with the pet at grandma's and its needs frozen

#### Scenario: Coming home
- **WHEN** the child taps the house after the trip
- **THEN** the pet comes home under the normal call-home rules, with nothing lost

#### Scenario: Egg not yet hatched
- **WHEN** holiday mode is saved while the active pet is still an egg
- **THEN** the option has no effect and clears

### Requirement: Settings override the compiled defaults
The care schedule SHALL use the stored school days, school times, bedtime and wake time when present. Each value that is missing or invalid SHALL fall back to its compiled default. With no settings at all, behaviour SHALL be identical to the compiled defaults.

#### Scenario: Stored bedtime
- **WHEN** the stored bedtime is 20:30
- **THEN** the pet's night and the tuck-in grace start at 20:30, not 20:00

#### Scenario: No settings
- **WHEN** setup was postponed with Later
- **THEN** the compiled school and bedtime defaults apply

### Requirement: Settings are readable by other features
The firmware SHALL offer read-only access to the child's name, the birthday, the language and the schedule. The name SHALL read as empty when not set. The birthday SHALL read as "no birthday" (month 0) when not set, falling back to the compiled birthday setting.

#### Scenario: Name not set
- **WHEN** setup was postponed
- **THEN** the child's name reads as empty, and the birthday reads as the compiled birthday, or none

#### Scenario: Name set
- **WHEN** setup saved the name "Chloë" and the birthdate 21 June 2015
- **THEN** the name reads "Chloë" and the birthday reads as month 6, day 21

### Requirement: Greetings and birthday use the child's name
Once this change lands, the birthday decoration SHALL use the stored birthday. Greetings and the birthday banner SHALL include the child's name when it is set ("Fijne verjaardag, Chloë!"), and leave it out when it is empty ("Fijne verjaardag!").

#### Scenario: The birthday
- **WHEN** the stored birthday is today, and the child's name is Chloë
- **THEN** the birthday decoration shows, and its banner includes "Chloë"

#### Scenario: No name
- **WHEN** the child's name is empty and a greeting is shown
- **THEN** the greeting is shown without a name and without a stray comma

### Requirement: Language setting
The stored language SHALL override the compiled default language for all pet text from the next boot. With no stored language, the compiled default language (Dutch) SHALL be used. The language SHALL be changeable in settings mode.

#### Scenario: Switch to English later
- **WHEN** a grown-up changes the language to English in settings
- **THEN** after the restart, the pet's text is in English

### Requirement: Factory reset
A factory reset SHALL be offered on the setup page in settings mode, behind a typed confirm, and through the BOOT button hold. It SHALL erase all saved data: settings, Wi-Fi credentials, and every pet-related namespace and key (care, life stages, play and grove). Then the device SHALL restart into first-time setup, and every animal SHALL start again as its own egg.

#### Scenario: Before gifting
- **WHEN** the parent confirms a factory reset on the settings page
- **THEN** the device restarts into the language screen, and after setup every animal is an egg again, with no play or grove progress kept

#### Scenario: Reset cancelled
- **WHEN** the reset confirm is cancelled
- **THEN** nothing is erased

### Requirement: Settings stay on the device
The child's name, birthdate and the Wi-Fi password SHALL be stored only on the device. They SHALL NOT be sent to any outside service. The only outside traffic SHALL be the time request at boot, which carries none of them.

#### Scenario: Normal day
- **WHEN** the device boots, syncs the time and runs
- **THEN** no request other than the time sync leaves the device, and it contains no name, birthdate or password

### Requirement: Stored Wi-Fi password is never shown
The stored Wi-Fi password SHALL never be sent to the setup page or shown on the screen. When the network name is unchanged, an empty password field on a save SHALL keep the stored password.

#### Scenario: Reopening settings
- **WHEN** settings mode opens for a device with a stored password
- **THEN** the password field is empty with an "unchanged" hint, and the page source does not contain the password

#### Scenario: Save without retyping
- **WHEN** the grown-up changes only the bedtime and leaves the password empty
- **THEN** the stored network and password are kept

### Requirement: Settings are separate from the pet save
Settings SHALL be stored apart from the pet save, with their own version. A pet save upgrade or reset SHALL NOT change the settings, and a settings upgrade SHALL NOT change any pet's save.

#### Scenario: Pet save reset
- **WHEN** any pet-related save (care, life stages, play or grove) is reset to a fresh state, for example when a developer resets to the egg
- **THEN** the name, birthday, Wi-Fi, timezone, language and schedule are unchanged

### Requirement: No developer data in the gift build
A developer build MAY pre-fill or skip setup from developer-only values. The gift build SHALL contain no developer Wi-Fi credentials, and a factory reset on it SHALL always lead to first-time setup.

#### Scenario: Gift build after reset
- **WHEN** the gift build is flashed and a factory reset is done
- **THEN** the device opens first-time setup with empty fields and the default language

### Requirement: Setup mode fits device memory
In setup mode, with the access point, the setup page and the setup screen all active, the device SHALL keep at least 40 KB of free heap at every point. No setup step SHALL fail for lack of memory.

#### Scenario: Busy phone
- **WHEN** a phone joins, opens the setup page, rescans networks and saves
- **THEN** the serial heap log stays at or above 40 KB free throughout
