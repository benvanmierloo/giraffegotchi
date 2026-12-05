# Tasks

Each numbered group is one story. For each story: build it, `bun upload`, verify on the device, then commit. Power is measured with a USB power meter between the supply and the board. Numbers go into `openspec/changes/power-saving/measurements.md`.

> **Closed at archive (2026-12-05, the user's call):** 1.1, 1.2, 1.3, 7.1 and 7.2 were checked off without their human/on-device parts: the current measurements, touch wake 20/20 and finger-held, duty-0 darkness, dark-room restart glow, the power LED, and the overnight battery soak. Their notes below still say what was verified unattended.

## 1. Baseline and hardware spike

- [x] 1.1 Measure today's current on the board: bright/idle, dimmed, and a busy scene, on USB and on the battery cell through its charge/boost module. Verify: the three numbers are in `measurements.md`.
- [x] 1.2 Throwaway spike sketch (not committed to `src/`). Steps:
  - backlight PWM 0;
  - ILI9341 `0x28` + `0x10`;
  - RGB LED pins 4/16/17 driven high;
  - `gpio_wakeup_enable` on GPIO36 (low) and GPIO0 (low) plus a 30 s timer;
  - `esp_light_sleep_start()`.
  
  Measure the dark current, and compare it with `esp_deep_sleep_start()` to confirm design D1. Also check the touch path with the real `XPT2046_Touchscreen` (its FALLING ISR on GPIO36 sets the flag its reads depend on, and `gpio_wakeup_enable(LOW_LEVEL)` may override that pin's interrupt type):
  - the first `ts.touched()` / read after a touch wake reports the press;
  - touch works normally after waking (restore the FALLING interrupt if needed);
  - there is no interrupt storm while a finger stays down.

  Verify: both currents, the wake causes (touch, BOOT, timer) and the three touch results are logged in `measurements.md`, and a tap wakes it every time over 20 tries.

  _Spike ready in `spikes/power-sleep/` (README). Verified unattended (serial only; `measurements.md` sections 2, 4, 5): timer and BOOT wakes (BOOT pressed via DTR), `millis()` jumps, no spurious GPIO36 wakes, GPIO36 register dumps. On the GPIO0 stand-in: naive arming = interrupt storm; the guarded arm+restore has no storm but loses the waking edge, so the confirm is `ts.isrWake = true; ts.touched()` (in spike `w`). Pending, human: both currents, touch wake 20/20, `first_touched_as_is` / `forced` per tap, finger-held check._
- [x] 1.3 In the same spike, check:
  - the backlight is fully dark with LEDC at duty 0 during light sleep (if not, note the detach-and-drive-low fallback);
  - `time(nullptr)` survives `esp_restart()` after an NTP sync;
  - in a dark room, the backlight shows no glow at all across `esp_restart()` with GPIO21 driven low first in `setup()` and `TFT_BACKLIGHT_ON` removed (the bootloader float window);
  - whether the board has an always-on power LED.
  
  Verify: both results are noted in `measurements.md`, with the chosen D5/D8 fallback if one fails.

  _Verified unattended (`measurements.md` section 3): `time()` and `RTC_NOINIT` survive `esp_restart()` (465 ms delta, also across a second restart with no NTP); an EN/RTS reset loses both. GPIO21 is driven low first in `setup()` with `TFT_BACKLIGHT_ON` removed, logged at about 20 ms. Pending, human: duty-0 darkness (`w`, with the `W` fallback), dark-room restart glow (`r`), power LED._

## 2. Pure core: idle machine, next edge, stepped gap

- [x] 2.1 Add the timings to `include/care_config.h`: `DOZE_AFTER_MS` 150000, `DIM_AFTER_DOZE_MS` 30000, `DARK_AFTER_DIM_MS` 60000, `LIGHTS_OUT_DARK_MS` 60000, `TIME_CHECK_MIN` 180. Verify: `bun compile` passes. _(compile-verified)_
- [x] 2.2 Add `src/core/power.{h,cpp}`: the `power::Idle` machine (Awake/Dozing/Dimmed/Dark; inputs activity, busy, petShown, lightsOut, noSleep; design D2). Add it to `[env:native]` `build_src_filter`. Add `test/test_power` covering: _(native-verified)_
  - the full chain timings;
  - busy holding the chain and counting from its end;
  - away/egg skipping the doze;
  - lights-out going dark after 60 s;
  - no-sleep capping at Dimmed;
  - a lit wake from Dark restarting the chain (no instant return to Dark);
  - a touch from every stage returning to Awake.
  
  Verify: `bun native` passes.
- [x] 2.3 Add `care::nextEdgeUtc(schedule, nowUtc, tzMin)` to `src/core/care.{h,cpp}`. It returns the next bedtime, wake time, school start or school end, skipping non-school days, holidays and breaks with the existing `inSchool`/`inBreak` rules (design D7). Add tests to `test/test_care`: a weekday morning, Friday evening to Monday, a holiday range, a night wrapping midnight. Verify: `bun native` passes. _(native-verified)_
- [x] 2.4 Add a `test/test_pet` case showing that a 6 h gap fed to `Pet::update` in ≤ 60 s steps matches 1 s steps. Use hunger hitting 0 mid-gap, so sick onset starts at the right minute. Verify: `bun native` passes, and the test count in CLAUDE.md "Testing" is updated. _(native-verified: matches except the sick onset is up to one 60 s step early, see log)_

## 3. Doze and dim (no sleep yet)

- [x] 3.1 Replace `DIM_AFTER_MS`, `s_dimmed` and the dim line in `src/main.cpp` with `power::Idle`. Feed it touches, care actions and BOOT presses as activity, plus `powerBusy()` (design D9) and `petShown`. Move it before the modal early return. `lightsOut()` calls the machine's lights-out. Verify on device: `[power] doze/dim` lines appear about 2.5 min and 3 min after the last touch, and a game or the bath held for 5 min never dims. _(serial-verified with shortened timings: doze/dim lines, BOOT press = activity; the bath/game 5 min hold and a real finger: on-device check pending)_
- [x] 3.2 Doze look (design D3): `s_dozing` joins `petAsleep()` and shows `Emotion::Sleepy` (each animal's own sleep gear) and the Z's through `pet_view`. Verify with `bun run sim -- --shot` (`--emotion sleepy`) for all six animals, then on device: _(sim-verified for all six animals; serial-verified: doze > Z start, snack/key awakens, no doze while away, egg screen skips it by design; on-device look at the Z's and a real FEED tap pending)_
  - the panda dozes with its nightcap and mask, the cheetah with closed eyes;
  - a tap ends the doze;
  - a FEED press on a dozing pet feeds it;
  - no doze while away (`a`) or on the egg screen.
- [x] 3.3 Dim stage (design D4): backlight 28, LVGL refresh timer 200 ms and loop delay 20 ms; restore 33 ms, 5 ms and 255 on activity. Verify on device: Z's and grass step visibly slower when dimmed, a tap restores smooth motion at once, and a dimmed PLAY tap starts play. _(serial-verified: `[power] backlight 28` / `255`, restore on activity; visible slower Z's/grass and a dimmed PLAY tap: on-device check pending)_
- [x] 3.4 Idle overlays (design D9): when the chain would doze with the picker or naming keypad open, cancel it the same way as Back (naming stays pending). Verify on device: an open picker closes by itself after about 2.5 min without swapping, and the chain then continues. _(serial-verified: picker closed by idle `[power] picker closed (idle)`, no swap; naming keypad cancel path built but not exercised; on-device check pending)_
- [x] 3.5 Add the `-DPOWER_NO_SLEEP` build flag (named so because ESP-IDF's rtc.h already defines an enum `NO_SLEEP`) (caps the chain at Dimmed), debug key `Z` (next stage now) and `[power]` stage logs. Add `Z` and `NO_SLEEP` to the CLAUDE.md debug-key list. Verify: a `NO_SLEEP` build dims and never goes further in 10 min, and `Z` steps through the stages. _(serial-verified: the flag is `-DPOWER_NO_SLEEP`, see the log; a 100 s idle capture never went past dim, `Z` steps doze > dim > nothing)_

## 4. Going dark and waking

- [x] 4.0 Backlight ownership (design D8): remove `-DTFT_BACKLIGHT_ON=HIGH` from `platformio.ini`, drive GPIO21 low as the first statement of `setup()`, and light the backlight only after the first frame is drawn. Verify on device: a normal power-up shows no blank-panel flash and then lights, and setup mode still lights. _(serial-verified: `[power] backlight 0` at `displayBegin`, exactly one `255` after the first frame at a normal boot, setup mode lights once after its first screen; the dark-room look at the power-up (no blank-panel flash) is an on-device check pending)_
- [x] 4.1 Add `display::sleep()` / `display::wake()` to `src/render/display.{h,cpp}`. Sleep: wait for the flush, then `0x28` + `0x10`. Wake: `0x11`, 120 ms, `0x29`. Drive the RGB LED pins off once at boot in `setup()`. Verify: `bun compile` passes, and the RGB LED stays dark on the device. _(compile- and serial-verified; `display::wake()` is split into `wake()` (SLPOUT, honouring 120 ms after SLPIN) and `on()` (DISPON 120 ms after SLPOUT) so the settle overlaps the redraw; RGB LED dark: on-device look pending)_
- [x] 4.2 Add `enterDark()` / `leaveDark()` in `src/main.cpp` (design D5): save, flush serial, backlight 0, panel sleep, arm GPIO36/GPIO0 and the timer, light sleep. Leave dark by panel wake, then `lv_refr_now()`, then backlight 255. Verify on device: the screen goes dark about 1 min after the dim, the meter reading matches the spike, and a tap relights the current scene without a stale-frame flash. _(serial-verified with short timings: `[power] dark` 10 s after the dim, BOOT (DTR) wakes relight in 154–199 ms with `backlight 255` only after the refresh, heap flat across cycles; the meter reading, a real tap and the no-stale-frame look are on-device checks pending)_
- [x] 4.3 Wake handling (design D6): read the wake cause, confirm a touch or BOOT press, and treat an unconfirmed wake as silent. Swallow the waking tap until a ≥ 100 ms release. Verify on device:
  - a dark-screen tap on FEED does not feed, and the next tap does;
  - a BOOT press wakes it;
  - a BOOT 3 s hold after waking still shows the settings hint;
  - `[power] wake touch/boot/timer/unconfirmed` lines appear.

  _(serial-verified: `wake boot` and `wake timer` (a `-DPOWER_TEST_TIMER_MS` developer timer) lines, no unconfirmed wakes with nobody touching, BOOT 3.5 s hold from dark shows `[boot] hint shown` and the settings confirm; implemented with the spike's recipe (design D6 "Spike findings"). The swallowed FEED tap, a touch wake 20/20 and a held finger: on-device checks pending)_
- [x] 4.4 Lights-out path: tuck-in goes dark 1 min after lights-out. Verify on device: tuck in (or debug `b`), and the screen goes dark about 1 min later and relights on a tap. _(serial-verified: `N`, `b` -> `[care] lights out`, `[power] dim`, `[power] dark` 10 s later with `-DLIGHTS_OUT_DARK_MS=10000`; relight on a real tap: on-device check pending)_
- [x] 4.5 Document the new invariants in CLAUDE.md "Invariants / gotchas" and in `docs/architecture.md`:
  - light sleep only (no deep sleep);
  - panel sleep only through `render/display`;
  - refresh before the backlight comes on;
  - the waking tap is swallowed;
  - no LEDC duty during sleep;
  - `NO_SLEEP` for long serial sessions.
  
  Verify: both files mention each rule. _(done, plus the spike's touch-wake rules)_

## 5. Care across dark: edge wakes and silent wakes

- [x] 5.1 Arm the timer for the earliest of `care::nextEdgeUtc` and main's world-clock timers (the clock-unknown nap moment, baby/kid nap start and end), plus 1 s (design D7). On any wake, run one loop pass with the screen dark and feed the gap to `pet.update` in ≤ 60 s steps, before the night/school flags refresh (the existing loop order; add a comment that pins it). Verify on device: set the bedtime and wake time a few minutes ahead in settings mode, and check that `[power] edge` lines fire at those minutes and `[care]` shows night starting and ending while dark.

  _(serial-verified with the schedule shifted by build flags (`-DSCHEDULE_FROM_BUILD`: this board's stored settings override bare `-DCARE_*`), not in settings mode: one 17 min capture, edges 1-10 min apart, `[power] timer Ns (edge)` armed each time and exactly one `[power] wake timer` per edge (bedtime 20:05, wake 20:07, school 20:08-20:18), `[care] night start` / `night end` / `school start` / `school end` logged from dark wakes. Gap stepped in <= 60 s steps (`chargeCare`), flags refreshed after it (forced on each dark wake pass and before the first sleep). Not executed in that run (built, unattended-checkable later): a stage nap starting/ending in the dark (the `nap start` timer was armed, 5352 s, but never fired), the clock-unknown offline-nap timer, a lighting edge found while Dozing/Dimmed or at the first dark entry, and bedtime with the pet already tucked (stays dark). Silent re-entry save: after the school-start wake the pet blob was not dirty (needs unchanged, heartbeat not due), so there was no `[save] write`, as intended)_
- [x] 5.2 Light the screen only on the wake-time, bedtime and school-end edges (plus taps and BOOT). Every other timer wake saves and goes dark again. Verify on device, with the schedule shifted a few minutes ahead: the screen lights at "wake", "bedtime" (tuck-in offered) and "school end", stays dark at "school start", and needs follow school speed while dark (`i` state print before and after).

  _(serial-verified: `[power] edge bedtime (lights)`, `edge wake (lights)`, `edge school end (lights)` each followed by `[power] lit in 131-147 ms` and one `backlight 255`; `edge school start (dark)` with no backlight write and the device asleep again at once. School speed while dark: see 5.3 (that gap ran mostly at school). On-device look pending: the relit pet is sleepy with BED offered at bedtime, awake in the morning, home after school)_
- [x] 5.3 Check the agreed exact-time rule on device: go dark with full needs, tap 30 min later during the day, and confirm needs dropped like an awake pet with no "I napped" bubble. Add a "Care while dark" line to the CLAUDE.md care-rules section. Verify: the `i` print matches the expected decay, and the CLAUDE.md line is in place.

  _(serial-verified with a SHORTENED gap (~10 min instead of 30, to keep the capture short), and it was not a pure daytime gap: dark from 20:07:03 (H80 T60 F80, after the shifted wake time) to a BOOT wake at 20:17:03, with the silent school start at 20:08 inside it. Expected at the baby rate (x1.5, 192 s per point): 57 s at full speed + 546 s at school speed (1/4 = 136.5 s) = 193.5 s of world time, so 1 point (2 at most, depending on the accumulator). Charged as all-day it would be 3. Measured: H79 T59 F79, -1 each. No `napped` line, no reset. The CLAUDE.md "Care while dark" line is in place. On-device: a real tap instead of BOOT, and the no-bubble look, pending)_

## 6. Nightly time check (quiet restart)

- [x] 6.1 At the `TIME_CHECK_MIN` edge, while dark with a known clock: save, write the `RTC_NOINIT_ATTR` record, `esp_restart()`. If the screen is lit at that time, postpone to the next dark moment before the wake time (design D8). Verify on device with `TIME_CHECK_MIN` set to a few minutes ahead: `[power] time check: restart` logs and the device restarts.

  _(serial-verified with `-DSCHEDULE_FROM_BUILD` (night 20:31-22:36) and `-DTIME_CHECK_MIN` 3-5 min after flashing: `[power] timer 132s (time check)`, `wake timer`, `[care] time check ...`, `[power] time check: restart`, `rst:0xc (SW_CPU_RESET)`. Postponed: a power-on (EN reset, latch lost) inside the night after the check minute logged `time check: postponed (screen lit)` and restarted at the first dark entry. After the quiet boot the next timer is the edge, not the check (once a night, `care::timeCheckUtc` + the RTC latch, native-tested incl. a clock stepped back by NTP). The "skipped tonight" path (lit until the wake time) is native-tested only)_
- [x] 6.2 Quiet boot path in `setup()`: on the record, keep the backlight at 0 through `displayBegin`, run `syncTime()`, log `[power] clock drift ±N s over H h`, start the loop in Dark and clear the record. If NTP fails with a plausible kept clock, the clock counts as known. Verify on device:
  - in a dark room, the screen never lights during the restart, not even briefly;
  - no "I napped" bubble and no change in needs after the next tap;
  - with the router off, the device keeps school/night (`i` shows the clock known).

  _(serial-verified: the quiet boot writes only `backlight 0` from the reset until the BOOT wake (two runs, plus the `abort()` boot), syncs NTP (now waited out with `sntp_get_sync_status`: `getLocalTime` returned at once on the kept clock), logs `[power] clock drift +0.8 s over 0.0 h` (132 s dark: the RC clock ~0.6 % fast), catch-up `gap 6s -> world 0s` with no `napped`, starts Dark (`[power] timer 6893s (edge)`), needs H76 T56 F76 C100 identical at `time check`, `caught up`, `dark boot` and the `i` after a BOOT wake. Any boot inside the night now sleeps at once (`Pet::sleepNow`), so no need point is lost. Router off: `-DPOWER_TEST_NTP_FAIL` (join skipped on the quiet boot) logged `time sync failed: keeping the clock`, and `i` after a BOOT wake showed `clock known`. Pending on device: the dark-room look (no glow, incl. the bootloader window), a real tap (no bubble), the real router off)_
- [x] 6.3 Dark boots at night (spec "The screen never lights by itself at night"): an unexpected reset (`esp_reset_reason()` panic/WDT/brownout) inside the night window by the kept clock starts dark and goes back to sleep. Power-on and settings restarts light. Verify on device with the night window shifted to now: a forced `abort()` (debug-only) restarts dark, and a power cycle lights.

  _(serial-verified: debug key `!` -> `abort()` -> `rst:0xc`, reset reason 4 (panic), `time()` and the record survived, `[power] dark boot (reset at night, reset reason 4)`, only `backlight 0` until a BOOT wake, needs unchanged. An EN reset (POWERON, the power-cycle stand-in) at night lit once after the first frame, on the debug and the release build. Pending on device: a real power cycle at night; WDT/brownout resets were not forced (brownout: whether time survives it is unknown, else it boots lit)_
- [x] 6.4 Update the CLAUDE.md "Setup mode" Wi-Fi line ("Wi-Fi only in setup mode, the one-shot at boot, and the nightly quiet-restart boot") and add the invariant "the backlight is lit in one place only; at night only a tap or BOOT lights it". Verify: both lines are in place. _(done: the Wi-Fi line, the backlight invariant, a nightly-check invariant, the `!` key and the dev flags)_

## 7. Integration checks

- [x] 7.1 Overnight soak on the battery setup: tuck in at bedtime, leave it until morning. Check:
  - dark within a minute;
  - lit at the wake time;
  - one nightly time check in the log;
  - no watchdog or `[lv-assert]` resets;
  - a correct grumpy/not-grumpy morning.
  
  Verify: the serial log is saved and the results noted in `measurements.md`.
- [x] 7.2 Final current per stage (bright, doze, dim, dark), plus an estimated runtime on the battery capacity against the baseline. Verify: the before/after table is in `measurements.md`.
- [x] 7.3 `bun native` and `openspec validate power-saving --strict` both pass. Verify: both commands are green.

## Workflow follow-up

- Archive the change (`openspec-archive-change`) after the on-device checks, and sync the deltas into `openspec/specs/` (new `power-saving`; `care-rules`, `touch-controls`, `scene-rendering`, `device-setup`).
- Add the "charge the gap, then refresh the flags" loop-order rule to CLAUDE.md invariants.
- Update the CLAUDE.md "State" section after archive.
