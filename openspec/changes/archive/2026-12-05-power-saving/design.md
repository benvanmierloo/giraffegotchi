# Design

## Context

See proposal.md for motivation and specs/ for the required behaviour. Current state on `main`:

**Idle and backlight** (`src/main.cpp` ~661–680, ~2023)
- `s_lastInteract`, `s_dimmed` and `DIM_AFTER_MS` (5 min) drive one stage: backlight PWM 28/255 on GPIO21.
- `wakeScreen()` restores full brightness on any touch. `lightsOut()` dims at tuck-in.
- The modal branch (picker / naming keypad) returns before the dim check, so a forgotten picker never dims.

**Frame rate**
- `LV_DEF_REFR_PERIOD 33` (`include/lv_conf.h`), and `loop()` ends in `delay(5)`.
- LVGL's tick is `lv_tick_set_cb(millis)` (`src/render/display.cpp:64`).

**Care tick**
- `pet.update(now - lastTick)` runs every pass (`main.cpp` ~1936). `feedNight` and `feedSchool` set the night/school flags from the wall clock each frame.
- `Pet::update` is wall-time in; it applies night pause and the school 1/4 itself. It is correct for any elapsed time **as long as the flags don't change inside it**.
- Main also owns two timers that change the world clock: the clock-unknown nap (`NAP_AFTER_MS`, 2 h untouched) and the baby/kid daytime nap.

**Touch**
- XPT2046 on VSPI, PENIRQ on GPIO36 (an RTC-capable input).
- `XPT2046_Touchscreen` ends every read with command `0xD0` (PD=00: power-down with PENIRQ enabled). That was verified in `.pio/libdeps`, so the IRQ line is live between reads and while the chip idles.

**Wi-Fi**
- `syncTime()` runs once in `setup()` before LVGL. CLAUDE.md records that bringing Wi-Fi up after LVGL's objects exist failed for lack of heap.

**Board**
- The CYD has no battery gauge, no VBUS sense and no 32 kHz crystal. In light sleep the RTC runs on the internal RC oscillator.
- The RGB LED (GPIO 4/16/17, active low) is never driven by the firmware.

## Goals / Non-Goals

**Goals:**
- Lowest practical current while dark, with instant (<~250 ms) wake to the exact scene.
- Care correctness across any dark gap, with no special-case care math: the existing `Pet::update` path stays the one source of truth.
- The idle logic and the next-edge computation are pure and native-tested.

**Non-Goals:**
- True ESP32 deep sleep.
- A night-clock mode, or USB/battery detection.
- Battery level display.
- Hardware mods such as removing the power LED. These may be noted from measurements, not done.
- Any change to setup mode's own dimming.

## Decisions

### D1. Light sleep, not deep sleep
"Dark" uses `esp_light_sleep_start()`. RAM, LVGL state, the rig and the arena all stay as they are, and wake takes microseconds plus the panel's ~120 ms sleep-out.

Deep sleep was rejected:
- It reboots on every wake: `setup()`, arena, LVGL build, and Wi-Fi/NTP (up to ~18 s).
- Every tap would go through the boot catch-up rules (cap 4 h, floor 25), which contradicts the agreed "exact time" rule.
- The CYD's own idle draw (LDO quiescent current, red power LED) likely dwarfs the ESP32's light-vs-deep difference (~0.8 mA vs ~10 µA).

Task 1 measures both before we commit further. If light sleep turns out to cost far more than the board floor, we revisit.

### D2. A pure idle machine in core: `src/core/power.{h,cpp}`
`power::Idle` has four stages: `Awake`, `Dozing`, `Dimmed` and `Dark`.

Inputs:
- `activity(now)`: a touch, a care action, or a BOOT press.
- `busy`, sampled each pass: while true, the idle reference is held at `now`, so the chain counts from the end of the activity.
- `petShown`: false while away or on the egg screen, which skips `Dozing`.
- `lightsOut(now)`: jumps straight to `Dimmed`, with `Dark` after `LIGHTS_OUT_DARK_MS`.
- `noSleep`: caps the chain at `Dimmed`.
- `litWake(now)`: a wake that lights the screen (tap, BOOT, wake-time or school-end edge) returns to `Awake` and restarts the chain from `now`. Without it, a 07:00 wake would fall straight back to `Dark`.

The machine is a pure function of `(stage, timestamps, inputs, now)` and returns the stage plus an edge flag. Timings live in `include/care_config.h`:
- `DOZE_AFTER_MS` = 150 000
- `DIM_AFTER_DOZE_MS` = 30 000
- `DARK_AFTER_DIM_MS` = 60 000
- `LIGHTS_OUT_DARK_MS` = 60 000

It replaces `DIM_AFTER_MS`, `s_dimmed` and the ad-hoc dim line. Native tests cover each transition, busy holding the chain, the away path, lights-out, no-sleep, a lit wake from `Dark`, and a touch from every stage.

**Why pure:** the chain has many inputs and edge cases (lights-out, away, busy ending). A table of native tests is cheaper than on-device trial and error, and it follows the project's core/orchestration split.

### D3. The doze is a view state, not a care state
`Dozing` sets a main-side `s_dozing` that:
- joins `petAsleep()`, so tricks are refused (in practice a touch returns the stage to `Awake` before it is handled);
- shows nothing: the pet keeps its real mood (`shownEmotion()` ignores the doze).

*Revised 2026-12-05 (user decision):* the doze first showed the sleeping look (`Emotion::Sleepy`, sleep gear, Z's). On the device that made every pet look like it went to bed after 2.5 min, also at noon, which reads as real sleep and clashes with the real naps and night. The sleeping look now means real sleep only (night, the baby/kid nap, the clock-unknown nap); the dim backlight is the only sign of the idle chain.

`Pet` is never told, so the world clock keeps running (spec: dozing changes no need, mood or timer). Any touch is `activity`, so the stage returns to `Awake` *before* the touch is handled, and the press acts normally. That is why a cuddle on a dozing pet wakes it, unlike the night-sleep heart-only rule.

The egg screen and the away pet skip the doze (`petShown == false`).

### D4. The dim stage: backlight and LVGL refresh period only
- On entering `Dimmed`: backlight 28, `lv_timer_set_period(lv_display_get_refr_timer(disp), 200)` (~5 fps), and the loop delay goes from 5 to 20 ms. The touch indev timer keeps its period, so taps stay prompt.
- On leaving: refresh period 33 and backlight 255.

The CPU stays at 240 MHz. The stage lasts 60 s. At 80 MHz a busy frame (30–50 ms) would take ~100–150 ms, so the CPU would be busy most of the 200 ms period and most of the saving would go. Not worth a clock switch and its risks (UART baud, LEDC).

### D5. Going dark: one ordered `enterDark()` in main, plus panel calls in `render/display`
The order is:
1. Save: `save::writeNow(pet)`, plus the life/play writes if dirty.
2. `Serial.flush()`.
3. Wait for any LVGL flush in progress to finish.
4. Backlight PWM to 0.
5. `display::sleep()`: ILI9341 `DISPOFF` (0x28) + `SLPIN` (0x10). This lives in `src/render/display.cpp`, which is the only code that talks to the TFT.
6. Arm the wake sources (D6).
7. `esp_light_sleep_start()`.

**GPIO21 across light sleep**
- Digital pads keep their level in light sleep.
- The risk is LEDC: its clock stops, and the output freezes at its current level.
- With duty 0 that level is low. Task 3.3 checks the backlight is really dark with the meter. If not, detach LEDC and drive the pin low first.

**RGB LED:** driven high (off) once at boot. It is not part of the sleep sequence.

**Leaving dark (`leaveDark()`)**
1. `display::wake()`: `SLPOUT` (0x11), 120 ms, then `DISPON` (0x29).
2. Invalidate the screen and call `lv_refr_now()`, so the panel shows the current scene.
3. Only then backlight 255. Without this, the first thing visible would be the stale pre-sleep frame still in the panel's memory.

`millis()` (esp_timer) is corrected across light sleep, so LVGL's tick and every loop clock just see a jump. The project uses no `lv_anim`, and loop-clock motion tolerates jumps.

### D6. Wake sources and the swallowed tap
- Armed: `gpio_wakeup_enable(GPIO_NUM_36, GPIO_INTR_LOW_LEVEL)` (PENIRQ) and `gpio_wakeup_enable(GPIO_NUM_0, GPIO_INTR_LOW_LEVEL)` (BOOT), then `esp_sleep_enable_gpio_wakeup()`.
- When the clock is known, also `esp_sleep_enable_timer_wakeup()` for the next edge (D7).
- After `esp_light_sleep_start()` returns, `esp_sleep_get_wakeup_cause()` tells GPIO from timer.

**GPIO wake**
- The device confirms a real press with one touch read or a BOOT level read.
- An unconfirmed wake, such as a glitch, counts as a silent wake: the gap is applied and the device goes dark again. This also guards against the ESP32's GPIO36/39 spurious-interrupt erratum, although Wi-Fi and ADC are off while dark.

**Confirmed touch**
- `s_swallowTouch = true`. `touchRead()` then reports `RELEASED` to LVGL until the raw touch has been released for ≥ 100 ms.
- The pet hit object, buttons and BOOK never see the waking tap (specs: power-saving "A tap wakes a dark screen", touch-controls "Screen wake").
- Only a wake from `Dark` swallows. `Dimmed` and `Dozing` taps act.

**Spike findings (2026-12-04)** (`measurements.md` sections 2 and 5; group 4 implements these, not the bare arming above):
- A bare `gpio_wakeup_enable(36, LOW_LEVEL)` rewrites GPIO36's interrupt type from the touch library's falling edge to low level, with its ISR still enabled: a finger down at the wake storms it (20 001 ISR calls measured on the GPIO0 stand-in), and `gpio_wakeup_disable` does not restore the type. So: `gpio_intr_disable(36)` (and GPIO0) **before** arming; after the wake `gpio_wakeup_disable` on both, GPIO0 back to `GPIO_INTR_DISABLE`, GPIO36 back to `GPIO_INTR_NEGEDGE` + `gpio_intr_enable`.
- The edge that woke the chip is lost (the ISR was off), so the library's `isrWake` stays false and `ts.touched()` would not even read the chip. The confirm is `ts.isrWake = true; ts.touched()` (one pressure read; the library clears the flag itself when nobody touches), done **before** the 120 ms panel wake. BOOT is confirmed by `digitalRead(0) == LOW`.
- A wake pin already low at entry makes `esp_light_sleep_start()` return `ESP_ERR_SLEEP_REJECT` (259) with cause `UNDEFINED`. That is handled exactly like a GPIO wake (the confirm runs), or a resting finger would spin enter → reject → enter.
- The implementation (`main.cpp` `powerDarkPoint` / `darkSleep`) does the dark work at ONE point, the top of `loop()`: the stage machine only latches Dark (it also runs from `touchRead` inside `lv_timer_handler`). A wake falls through into a normal loop pass with the panel still asleep and nothing rendered, so the care tick charges the gap first; a lit wake relights on the next loop top (`lv_refr_now`, DISPON, then the backlight).

### D7. Care across dark: wake at every edge, replay the gap in steps
A dark gap is applied by the normal care path. The flags must not change inside a gap, so the device never sleeps across an edge: the timer wake is the earliest of these, plus 1 s.
- The schedule edges: bedtime, wake time, school start and school end on a school day. These are new in core as `care::nextEdgeUtc(schedule, nowUtc, tzMin)`, which skips holidays and breaks with the same `inSchool` / `inBreak` rules and is native-tested.
- The main-owned world-clock timers: the clock-unknown nap moment and the baby/kid nap start and end.

On any wake:
1. Run one normal loop pass with the screen still dark. Its first `pet.update(now - lastTick)` charges the gap under the flags that held for all of it.
2. `feedNight` / `feedSchool` then flip at the edge exactly as on a lit screen.

The order is verified in `loop()`: `pet.update` (~line 1936) runs before the 60 s-throttled `updateDayNight` (~line 1958), and after any gap over a minute the throttle has expired, so the flags refresh in the same pass. The rule "charge the gap, then refresh the flags" becomes an invariant. A future change must not move the flag refresh above the care tick. So missed bedtime, grumpy mornings, school speed, sickness and grandma's all follow the existing rules.

**Step size**
- `pet.update` gets the gap in ≤ 60 s steps (`care::forEachStep`-style loop in main), so a need hitting 0 halfway through starts the sick-onset timer at the right minute.
- `Pet::update`'s accumulators already handle big steps for decay and poop. The steps protect the threshold timers.
- A native test asserts that stepping a 6 h gap matches 21 600 one-second updates.

**Which wakes light the screen**
- Only the wake-time, bedtime and school-end timer wakes, plus taps and BOOT, run `leaveDark()`. Bedtime lights up so the child gets the tuck-in cue. Without it, a dark device would miss the 60-minute tuck-in grace most nights and the pet would be grumpy most mornings (user decision, 2026-12-04).
- Every other timer wake re-enters dark right after the loop pass: save, then sleep.

**Clock unknown:** there are no schedule edges. The timer is armed only for main's nap moments, and taps wake as usual.

**Alternative rejected:** compute the gap's world time with `catchUpWorldMs` and add a new `Pet` path. That duplicates the threshold logic (sick onset, grandma, missed bedtime, the nap timers) in a second code path that could drift from the first. Waking at edges keeps one path.

### D8. Nightly time check: a quiet restart, not Wi-Fi in place
Bringing Wi-Fi up after LVGL is a known heap failure (CLAUDE.md). The 72 KB arena and LVGL's pool can't be released, so in-place NTP is rejected. Instead, one timer edge per night (`TIME_CHECK_MIN`, default 03:00 local, which must lie in the night window) does this, when the clock is known and the device is dark:
1. Save.
2. Write an `RTC_NOINIT_ATTR` record `{magic, reason = TimeCheck, utcBefore}`.
3. `esp_restart()`.

**The backlight is never on by accident.** Today the boot flashes the screen: `tft.init()` drives GPIO21 to `TFT_BACKLIGHT_ON` (TFT_eSPI.cpp ~line 786, enabled by `-DTFT_BACKLIGHT_ON=HIGH` in `platformio.ini`) before `displayBegin` sets the PWM. This change:
- removes `TFT_BACKLIGHT_ON` from the build flags, so TFT_eSPI never touches the pin;
- drives GPIO21 low as the very first statement in `setup()`;
- lights the backlight in one place only, after the first frame is drawn and only when the boot decides it should light (below). A normal boot gains from this too: no blank-panel flash.

What's left is the window between reset and `setup()` (bootloader, about 0.3 s), while GPIO21 floats. Whether the backlight glows then depends on the board's transistor circuit. Spike task 1.3 watches a restart in a dark room. If it glows, the fix is hardware (a pull-down on the gate) and is noted for the tester. Firmware can't reach that window.

**Which boots start dark**
- The `TimeCheck` record is set (the nightly check).
- An unexpected reset (`esp_reset_reason()`: panic, task/interrupt watchdog, brownout) while the kept clock says it's the night window. This catches low-battery brownout loops at night.
- Power-on resets and the settings/setup restarts (they carry their own intent) light as usual.

`syncTime()` runs before `displayBegin()` (`setup()` ~1657/1661), so the boot knows the time before it would light anything.

**On boot**, `setup()` sees the record and clears it, then:
- keeps the backlight off;
- runs the normal `syncTime()`;
- builds the scene as usual. It is not visible.

**Boot catch-up** then covers a gap of seconds, at night, so: 0 world time, no "I napped", and the existing rule that "a boot during the night SHALL NOT count as a new bedtime".

The loop starts in `Dark`, with the timer armed for the next edge.

**If NTP fails**
- ESP-IDF keeps the system time across a software reset: the RTC counter and its boot-time offset live in RTC registers.
- If `time(nullptr)` is still plausible (> `CATCHUP_MIN_VALID_UTC` and ≥ `utcBefore`), the boot treats the clock as known (`s_timeSynced = true`) instead of the clock-unknown rules (spec: device-setup "nightly check without network").
- Task 6 verifies on the board that time survives `esp_restart()`. If it doesn't, restore it from `utcBefore` plus the time the restart took.
- As built (user decision, 2026-12-04): this applies after ANY software or panic restart, not only the nightly check, as long as this chip synced that clock before (the RTC record's `lastSyncUtc`) and the clock is not older than that sync or the restart. A power-up has no kept clock.
- Any boot inside the night window calls `Pet::sleepNow()`: the pet is asleep at once, with no fresh 5-minute wake window, so a quiet or dark boot changes no need, and a power-on at night shows the sleeping pet (user decision, 2026-12-04).

**Drift is logged** on every nightly sync as `[power] clock drift ±N s over H h`, so we learn whether once a night is even needed.

**Postponing:** if the screen is lit at 03:00 (a child up at night), the check waits for the next dark moment before the wake time, or is skipped that night.

### D9. Busy, and the modal time-out
`powerBusy()` in main is true for:
- `s_mode != Normal`;
- `eat.active`;
- the growing-up party;
- the egg hatch sequence;
- `s_touchDown`;
- the kick ball in flight.

For the modals, the idle machine now runs **before** the modal early return. When it would enter `Dozing` while the picker or naming keypad is open, main cancels the modal (the same as Back) and the chain continues next pass. The naming keypad cancel must leave naming pending, as the life-stages rules already require for an interrupted keypad.

### D10. Developer aids
- `-DPOWER_NO_SLEEP` sets the machine's `noSleep` input: doze and dim still happen, `Dark` never does. (Renamed from `NO_SLEEP`, which collides with an ESP-IDF `rtc.h` enum.)
- `DEBUG_KEYS` builds still sleep, because serial input can't wake light sleep. CLAUDE.md will say "use `POWER_NO_SLEEP` with `DEBUG_KEYS` for long sessions".
- Debug key `Z` (unused today) advances to the next stage at once.
- Each stage edge, wake cause, silent edge and time check logs a `[power]` line. Each wake logs the gap and the free heap.

## Risks / Trade-offs

- [The board's idle draw (LDO quiescent current, power LED) dominates, so the dark current is still several mA] → measure every stage in task 1 and record the numbers in `measurements.md`. A hardware note (power LED, regulator) is optional follow-up and out of scope.
- [The battery's boost/charge module cuts power at low load (load-detect auto-off)] → note it in the docs. Choose a module without load detection for the battery cell; test a full night on the real battery setup.
- [Spurious GPIO36 wakes (ESP32 erratum, noisy panel)] → confirm the press (D6) and treat the wake as silent otherwise; log the count of unconfirmed wakes.
- [LEDC output not low during light sleep, so the backlight glows faintly] → verify with the meter; fallback: detach and drive GPIO21 low.
- [A task watchdog or idle-task WDT reset after a long light sleep] → check across a multi-hour sleep in the soak test. If it triggers, feed or unsubscribe around the sleep call.
- [A stale panel frame flashes on wake] → `lv_refr_now()` before the backlight comes on (D5).
- [A child taps during the dark-entry sequence (save + panel sleep, ~10–20 ms)] → PENIRQ low at sleep entry wakes at once. The tap is swallowed and the screen relights: harmless.
- [The doze pose change costs ~50–65 ms] → gone since the 2026-12-05 revision: the doze changes no pose.
- [Clock drift between nightly checks] → nightly sync; the drift log tells us if the interval is wrong.
- [A quiet restart that fails mid-boot lights the screen at 03:00] → any unexpected reset in the night window starts dark (D8), so a crash loop stays dark too.
- [The backlight glows while GPIO21 floats between reset and `setup()`] → checked in spike 1.3; the fix is hardware (gate pull-down) if needed.
- [The board has an always-on power LED that lights the bedroom] → hardware only (tape or desolder); noted in `measurements.md` if present.

## Migration Plan

- No save format change: care, life and play blobs are untouched.
- Ship behind the normal build. `-DPOWER_NO_SLEEP` is the instant rollback on a dev board.
- Measure before and after with a USB power meter (task 1 and the final task), on USB and on the battery setup.

## Open Questions

- The exact dark current on this board, and whether the power LED should be removed by hand. It doesn't change the firmware design.
- Whether once a night is the right time-check interval. The drift log answers this, and only the constant would change.
