# Measurements: power-saving

Board: ESP32-2432S028R (CYD), `/dev/cu.usbserial-XXX`. Arduino core 4.0 (ESP-IDF 6.1.1, platform
espressif32 9.0.0). The RTC slow clock is the internal 150 kHz RC (`CONFIG_RTC_CLK_SRC_INT_RC`,
1024 calibration cycles); the board has no 32 kHz crystal.

Spike: `spikes/power-sleep/` (separate PlatformIO project, never in `src/`). Its README lists the keys.
`drive.py` is the unattended host driver. The spike was removed at archive (2026-12-05); it lives on in
git history (`git show fbe7c3d:spikes/power-sleep/README.md`). Its serial logs are kept next to this file
in `spike-logs/`.

**Legend:** **A** = measured unattended by an agent on 2026-12-04 (serial only: nobody looked at
the panel, touched it or read a meter). **H** = needs a human (still empty).

## 1. Current (task 1.1 and the spike)

| What | USB | Battery + module | By |
|---|---|---|---|
| Today's firmware, bright idle (1.1) | | | H |
| Today's firmware, dimmed (1.1) | | | H |
| Today's firmware, busy scene (1.1) | | | H |
| Spike `b`: bright idle, awake, backlight 255 | | | H |
| Spike `k`: dark idle, awake (panel asleep, backlight 0) | | | H |
| Spike `w`: **light sleep**, LEDC duty 0 (between taps) | | | H |
| Spike `W`: light sleep, LEDC detached + GPIO21 low | | | H |
| Spike `d`: **deep sleep**, GPIO21 held low | | | H |
| Verdict D1 (light vs deep: is the board floor dominant?) | | | H |

## 2. Wake and clock behaviour (task 1.2)

| Check | Result | By |
|---|---|---|
| Timer wake | `wake=timer` every time: 2, 5, 10, 20, 60 and 300 s sleeps, `esp_light_sleep_start` err 0 | A |
| `millis()` across light sleep | Jumps by exactly the slept time on the device's own clock: error vs the requested sleep 0 ms (2/5/10/20 s), +1 ms (60 s), 0 ms (300 s). `esp_timer` and `gettimeofday` agree within ~0.3 ms (one GPIO wake: 54 ms) | A |
| Light-sleep clock vs real time | **The device clock runs fast while asleep**, in every run: +116 ms / 60 s (+0.19 %); +2655 ms / 300 s against NTP-synced host time (+0.89 %, right after WiFi); +1531 ms / 300 s (+0.51 %); +738 ms / 300 s (+0.25 %). Host-stamped serial lines, ±50 ms | A |
| BOOT (GPIO0) wake | `wake=gpio io0=0`, IO0 pulled low through DTR (see section 4) | A |
| Touch (GPIO36) wake | | H |
| Spurious GPIO36 wakes, nothing touching | 0 over every unattended sleep (about 20 sleeps, about 15 min dark); PENIRQ reads 1 when idle | A |
| Wake source already active at entry | `esp_light_sleep_start` returns at once with **err 259** (`ESP_ERR_SLEEP_REJECT` = `ESP_ERR_INVALID_STATE`), and the wake cause is **`UNDEFINED`, not GPIO**. Seen twice with IO0 held low at entry | A |
| GPIO36 registers after `ts.begin` | `int_type=2` (falling edge), `int_ena=0x01` (APP CPU), `wakeup_enable=0` | A |
| `gpio_wakeup_enable(36, LOW_LEVEL)` | `int_type=4` (**low level, overrides the library's falling edge**), `int_ena` still `0x01`, `wakeup_enable=1` | A |
| `gpio_wakeup_disable(36)` | `wakeup_enable=0` but `int_type` **stays 4**: the falling edge is not restored | A |
| Naive sleep, GPIO0 stand-in (falling-edge ISR left enabled, IO0 held low) | Woke on GPIO, then an **interrupt storm**: the ISR ran 20 001 times before the first instruction after `esp_light_sleep_start` (the spike's ISR guard stopped it at 20 000; the touch library's ISR has no guard) | A |
| Guarded sleep, GPIO0 stand-in (`gpio_intr_disable` before arming; after the wake `gpio_wakeup_disable`, `gpio_set_intr_type(NEGEDGE)`, `gpio_intr_enable`) | Wakes on GPIO with `int_ena=0`. **0 ISR calls** after the wake and after the re-enable: the edge from the sleep is not delivered. Pin held low for 1.5 s: 1499 loop passes, 0 ISR calls (no storm) | A |
| First `ts.touched()` after a touch wake, library alone (`first_touched_as_is`) | Expected mostly 0 (see the analysis). It may be 1 on some taps: the falling-edge interrupt is back on before the read, so contact bounce can set the flag. Spike `w` logs it per tap | H |
| Confirmed with `ts.isrWake = true; ts.touched()` (`forced`). **Pass: `forced=1` on 20/20** | Spike `w` logs it per tap | H |
| Touch wake 20/20 (spike `w`, tap the dark screen) | | H |
| Finger held about 5 s after a wake: `held-phase` loop alive, `pressed_reads` > 0, no storm | | H |
| Touch works normally after the sleeps (spike `h`) | | H |

**Clock note.** In light sleep, `millis()`, `esp_timer` and `time()` run on the RC slow clock, as the
slept time is computed. That clock read +0.19 % to +0.89 % fast in these runs, and the error varies
from run to run (each later 300 s run read lower). Extrapolated linearly from these short sleeps
(untested for hours-long sleeps), a 12 h dark night at +0.2 to +0.9 % would be 1.5 to 6.5 minutes. Awake time runs on
the 40 MHz crystal and is accurate. After a GPIO wake, `time()` and `esp_timer` differ by up to about
50 ms (timer wakes: under 5 ms); this does not accumulate. See "What changes for groups 4–6".

## 3. Backlight, clock across restart, boot (task 1.3)

| Check | Result | By |
|---|---|---|
| GPIO21 driven low as the first statement of `setup()` | Logged at about 20 ms of uptime (`gpio21_low_at_us=19880..20062`) on every boot | A |
| TFT_eSPI with `TFT_BACKLIGHT_ON` removed | The spike builds without `TFT_BL` / `TFT_BACKLIGHT_ON`. `tft.init()` never touches GPIO21; the backlight is lit only after the first frame (`[spike] backlight 255`) | A |
| `time()` across `esp_restart()` after NTP | **Survives.** Before 1796403929.457 s, after 1796403929.923 s: delta 465 ms (host wall 475 ms). A second restart with no NTP: delta 466 ms, still plausible. The ROM prints `rst:0xc (SW_CPU_RESET)` | A |
| `RTC_NOINIT_ATTR` marker across `esp_restart()` | Kept; the boot counter keeps counting | A |
| Time after an EN reset (the RTS pulse of `serial:capture --reset` and `drive.py`) | **Lost** (`utc=0.035`). The ROM reports `rst:0x1 (POWERON_RESET)`, and `RTC_NOINIT` is lost too (the boot counter restarts at 1) | A |
| Backlight fully dark at LEDC duty 0 during light sleep (`w`, dark room) | | H |
| If not: dark with LEDC detached + GPIO21 low (`W`) | | H |
| No glow across a restart in a dark room (`r`: quiet restart, backlight 0 for 10 s after boot) | | H |
| Always-on power LED on the board? | | H |
| Spike modes run unattended | Quiet restart `r`: `SW_CPU_RESET`, backlight 0 held 10 s, then 255 (time kept, 465 ms delta). Deep sleep `d`: `DEEPSLEEP_RESET`, timer wake after 60 s, holds released, time kept. `W`: LEDC detached, re-attached on wake. All via `serial:capture` (`--allow-reset`, `--boot`) | A |

## 4. BOOT through DTR/RTS (unattended BOOT presses)

The CYD has the usual two-transistor auto-reset circuit. Measured with the spike's IO0 monitor
(`drive.py pins`, `drive.py phantom`). pyserial `True` = line asserted.

| `dtr`, `rts` | IO0 | EN |
|---|---|---|
| False, False | high | high |
| **True, False** | **low** (the BOOT press) | high |
| False, True | (not held: this is the reset) | **low** |
| True, True | high | high |

| Check | Result | By |
|---|---|---|
| DTR asserted with RTS released, from idle (F, F) | IO0 low while held. 100 ms pulses gave clean edges (5/5) | A |
| DTR pulse 0.3 s, or held, while asleep | `wake=gpio io0=0`: a working BOOT stand-in | A |
| Dropping RTS from (T, T), the state a plain open leaves | Same (T, F) state: IO0 low. Tools that keep the port open with the defaults press BOOT this way | A |
| Plain open (pyserial defaults, as `serial:capture` does) while asleep | **No wake, no reset**: 4 close/reopen cycles | A |
| Close while asleep | No wake | A |
| Open with `dtr=False, rts=False` preset | **Resets the board** (`POWERON_RESET`): the OS asserts both lines on open, then pyserial clears DTR first, which passes through (F, T), EN low. Don't open that way when continuity matters | A |

`tools/serial_capture.py` now has `--boot "t:hold_s,..."` (BOOT presses through these lines, never
passing through EN low) and `--allow-reset` (expected software restarts and deep-sleep wakes are not
counted as crashes).

## 5. Touch-wake analysis (decides group 4)

- **The library.** `XPT2046_Touchscreen::begin()` attaches `isrPin` to GPIO36 on the FALLING edge, and
  the ISR sets the public `isrWake`. `update()` (behind `touched()` / `getPoint()`) returns *without
  any SPI read* while `isrWake` is false. `zraw` then keeps its last value, which is 0 after a release.
  Only `update()` clears `isrWake`, on a read with z < 75. The firmware polls every frame, so
  `isrWake` is false whenever nobody touches, and a press is seen only after a new falling edge.
- **`gpio_wakeup_enable(36, LOW_LEVEL)`** rewrites the pin's interrupt type from 2 to 4 and leaves the
  CPU interrupt enabled. `gpio_wakeup_disable` does not restore the type. Done naively, a finger
  still down at the wake fires the library's ISR in a loop. The GPIO0 stand-in measured 20 001 ISR calls
  before any task code ran. The library's ISR has no guard, so this starves the loop task (hang or
  watchdog) for as long as the finger stays down. **Naive = interrupt storm.**
- **Guarded recipe** (measured on GPIO0, the same GPIO matrix and wake path; GPIO36 registers
  dumped):
  1. `gpio_intr_disable(36)`, then `gpio_wakeup_enable(36, LOW_LEVEL)` (and GPIO0), then
     `esp_sleep_enable_gpio_wakeup()`. The wake still works with the interrupt disabled.
  2. After `esp_light_sleep_start()`: `gpio_wakeup_disable(36)`,
     `gpio_set_intr_type(36, GPIO_INTR_NEGEDGE)`, `gpio_intr_enable(36)`. Also
     `gpio_wakeup_disable(0)` + `gpio_set_intr_type(0, GPIO_INTR_DISABLE)`.
  3. No storm, and touch works afterwards, but the falling edge that woke the chip is **lost** (0 ISR
     calls after the re-enable). So `isrWake` stays false.
- **So the first `ts.touched()` after a touch wake does NOT report the press** with the library
  alone. The guarded recipe makes it return false without even reading the chip. With the finger
  held there is no new falling edge, so the press stays unseen until release and re-press. Group 4
  would read every tap as an unconfirmed wake. (The naive recipe *would* set `isrWake`, through the
  storm, but it hangs.)
- **Robust confirm** (implemented in spike `w`, `confirmTouch()`): after any GPIO wake **or a rejected
  sleep** (cause `UNDEFINED` / err 259), set `ts.isrWake = true` (a public member), then call
  `ts.touched()`. That is one SPI pressure read. z ≥ 300 means a confirmed touch. If nobody is touching,
  `update()` clears `isrWake` again by itself, so a spurious wake costs nothing. Do it **before** the
  120 ms panel wake. `digitalRead(36) == LOW` is a cheap pre-check for the log, but a quick tap may
  already be released by then, so the pressure read decides. BOOT is confirmed by `digitalRead(0) == LOW`
  right after the wake.
- **What was measured where**: the storm, the wake with the interrupt disabled and the lost edge were
  measured on the GPIO0 stand-in. On GPIO36, only the register rewrite was measured: nobody has seen
  a touch wake on GPIO36 yet.
- To verify on GPIO36 itself (human, spike `w`): every tap's `loop confirm` line must show `forced=1`
  (pass: 20/20). `first_touched_as_is` is mostly 0; an occasional 1 (contact bounce after the
  interrupt is re-enabled) does not mean the library alone is enough.

## 6. What changes for groups 4–6

1. **Group 4 (4.2/4.3)**: arm the wake with the guarded recipe above, never with a bare
   `gpio_wakeup_enable` on GPIO36. Confirm a touch with `ts.isrWake = true; ts.touched()`.
2. **Group 4**: `esp_light_sleep_start()` can return `ESP_ERR_SLEEP_REJECT` (259) with cause
   `UNDEFINED`, when PENIRQ or BOOT is already low at entry (a child touching during the dark entry,
   or a finger resting on the screen). Treat that like a GPIO wake (run the confirm), not as a timer
   wake or a silent one. Otherwise a resting finger spins enter → reject → enter.
3. **Groups 5/6**: the RC slow clock made time run 0.2–0.9 % fast in sleeps of 300 s or less. Extrapolated
   (unmeasured for long sleeps), that could be minutes per night. Edges (wake time, school end) fire early by the accumulated error until the nightly sync.
   The D8 drift log (`[power] clock drift ±N s over H h`) will show it. If it is minutes, learn a
   correction from the nightly NTP, or consider the 8MD256 slow-clock source; that needs a custom
   sdkconfig, which the precompiled Arduino libs don't offer.
4. **Group 6**: `time()` and `RTC_NOINIT` survive `esp_restart()`, so the D8 "kept clock" path works.
   They do **not** survive the EN/RTS reset that `serial:capture --reset` does (that one is a
   power-on reset). To test the quiet restart, trigger it from firmware (`esp_restart`) and capture
   without `--reset`, with `--allow-reset`.
5. **Testing BOOT unattended**: `serial:capture --boot "t:hold"` presses BOOT for real (IO0 low via
   DTR). A plain open never wakes or resets a sleeping board, so later agents can capture across dark
   periods. Opening with DTR/RTS preset to False resets it.
