# Proposal

## Why

The pet will run from a PKCELL Li-ion battery, and today the firmware never saves power. After 5 minutes idle it only dims the backlight to ~11%. LVGL keeps redrawing at up to ~30 fps, the CPU stays at 240 MHz, and the screen stays lit all night. A charge lasts roughly a day. Most of that drain happens while nobody is looking: at school, at night, on a shelf.

## What Changes

- **An idle chain: doze, dim, sleep.** With no touch, the device steps down in three stages. Each stage is visible and feels natural.
  1. **Doze** (~2.5 min idle): an internal step only (tricks are refused, modals close). The pet keeps its real mood: the sleeping look is for real sleep only (revised 2026-12-05). Rendering and brightness are unchanged.
  2. **Dim** (~30 s later): the backlight drops to ~11% and rendering drops to ~5 fps. The CPU keeps its speed: this stage lasts only a minute, and slower rendering at 80 MHz would eat the saving (see design).
  3. **Sleep** (~1 min after the dim): the screen goes fully dark. The backlight is off, the panel is put to sleep, rendering stops and the ESP32 enters light sleep. RAM is kept, so there is no reboot.
  - While the pet is away (school, grandma's) it is hidden, so it has no doze. The chain only dims, then sleeps.
- **Bedtime goes dark.** Tuck-in still dims at once (lights out). The device then sleeps 1 minute after lights-out.
- **Waking up.**
  - A tap or the BOOT button wakes the device instantly. The tap that wakes a dark screen is swallowed: it never presses a button.
  - The device also wakes by itself at the morning wake time ("the animal wakes up"), at bedtime (the cue to tuck the pet in, so a dark screen doesn't cause a grumpy morning), and when school ends ("home from school").
  - Each wake goes back through the same chain if nobody touches it.
  - A tap on a dimmed (not dark) screen works as today: it brightens the screen and acts.
- **Silent wakes.** At school start, and at its own timed naps, the device wakes with the screen dark, applies the change, and sleeps again.
- **Care runs on through sleep, exactly.** A sleeping device is a pet whose screen is off, not a pet that is switched off. When the device wakes, the time it slept counts with the normal rules: night counts 0, school 1/4, poop, sickness and grandma's all apply. The boot catch-up's 4 h cap and its floor of 25 do **not** apply. This also fixes the trap of charging a whole night as daytime.
- **Things that keep it awake.**
  - The chain waits while something is going on: a game, the bath, bedtime, the menu, eating, the growing-up party, a hatching egg, a finger on the screen, the kick ball.
  - An idle picker or naming keypad closes itself, then the chain runs.
  - Setup mode keeps its own dimming and never sleeps.
- **A daily time check.** In light sleep the clock runs on the ESP32's less accurate internal oscillator, and NTP only syncs at boot. Once a night the device does a quiet restart while the world is paused. The screen stays dark throughout, with no flash at all. It re-syncs the time over Wi-Fi, then goes back to sleep. If the sync fails it keeps its clock.
- **The screen never lights by itself at night.** Only a tap or BOOT lights it. A crash or low-battery reset at night starts dark too. Today's boot briefly flashes the backlight (TFT_eSPI switches it on during init); that goes, so the backlight is lit in one place only.
- **Developer aids.** A `-DPOWER_NO_SLEEP` build flag, a debug key to force each stage, and `[power]` serial logs.
- **Out of scope:** a night-clock mode when plugged in. The CYD cannot tell USB from battery without a hardware change.

## Capabilities

### New Capabilities
- `power-saving`: the idle chain (doze, dim, sleep), going dark after lights-out, what blocks it, the wake sources and the swallowed wake tap, the silent schedule wakes, the nightly time-check restart, and the developer no-sleep build.

### Modified Capabilities
- `care-rules`: a new requirement says care time keeps running exactly while the screen sleeps, under the normal rules and with no catch-up cap or floor. "Tuck in and lights out" itself is unchanged; going dark 1 min after lights-out is specified in `power-saving`.
- `touch-controls`: "Screen wake" separates a dimmed screen (the tap acts) from a dark screen (the tap only wakes).
- `scene-rendering`: "Smooth animation rate" applies while the screen is bright. A dimmed screen may animate at ~5 fps.
- `device-setup`: "One-shot Wi-Fi from stored settings" now also covers the nightly time-check restart. Each boot still uses Wi-Fi once. "Pet works when Wi-Fi fails later" now says a failed nightly check keeps the current clock instead of falling back to the clock-unknown rules.

## Impact

- **Code:**
  - `src/main.cpp`: backlight, idle timer, loop delay, care tick, wake handling, Wi-Fi boot path for the quiet restart.
  - A new `src/core/power.{h,cpp}`: the pure idle state machine and the next schedule edge, native-tested.
  - `src/render/display.{h,cpp}`: panel sleep and wake (the only code that talks to the TFT). Light sleep and its wake sources live in `main.cpp`.
  - `src/core/care.{h,cpp}`: the next-edge helper.
  - `include/care_config.h`: the timings.
  - `include/lv_conf.h` is unchanged: the refresh period is changed at runtime.
- **Hardware:**
  - GPIO36 (XPT2046 PENIRQ) and GPIO0 (BOOT) become wake sources.
  - GPIO21 (backlight) is driven low and held during sleep.
  - GPIOs 4/16/17 (RGB LED) are driven off.
- **Save:** no format change. The save is written before each sleep.
- **Tests:** new native tests for the idle state machine, the next-edge computation and the exact replay of a sleep gap. Power is measured on the board with a USB power meter, before and after.
- **Docs:** CLAUDE.md invariants (sleep rules, wake tap, care across sleep), debug keys, `docs/architecture.md`.
