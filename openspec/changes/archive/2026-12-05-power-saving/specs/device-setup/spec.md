# Spec Delta

## MODIFIED Requirements

### Requirement: One-shot Wi-Fi from stored settings
Outside setup mode, the device SHALL use Wi-Fi only once at each boot: it joins the stored network, syncs the time with the stored timezone, then turns Wi-Fi off. The nightly time-check restart is such a boot, so Wi-Fi SHALL be used at most once a night besides a power-up. A failed sync after a restart SHALL keep the clock the device already had (see "Pet works when Wi-Fi fails later"). The setup access point, web server and DNS server SHALL never run outside setup mode.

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
