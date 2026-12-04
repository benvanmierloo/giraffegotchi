# power-sleep spike (throwaway)

Hardware spike for the OpenSpec change `power-saving`, tasks 1.2 and 1.3. It's a separate PlatformIO
project, never part of `src/`. Results: `openspec/changes/power-saving/measurements.md`.

```sh
pio run -d spikes/power-sleep -t upload        # flash the spike (the pet firmware is replaced)
pio device monitor -d spikes/power-sleep       # serial menu (type the keys below)
bun upload                                     # back to the pet firmware afterwards
```

WiFi for the NTP test comes from the repo root `.env` (`WIFI_SSID`, `WIFI_PW`) through `env_flags.py`.
They are never printed. The spike uses no NVS, so pet saves survive.

## Keys (serial)

Every line the spike prints starts with `[spike]`. Serial input can't wake light sleep: the sleeping
modes check for keys only after a wake.

| Key | What it does |
|---|---|
| `p` | 20 s pin monitor, IO0 + IO36 (DTR/RTS mapping) |
| `g1` / `g2` | GPIO0 stand-in for the touch ISR: naive / guarded sleep (needs `drive.py proxy`, or a BOOT press held ~2 s) |
| `t` | timer light-sleep cycles 2/5/10/20 s, with GPIO36 + GPIO0 + timer armed |
| `T` / `L` | one 60 s / 300 s light sleep (dark) |
| `n` | WiFi + NTP, then `esp_restart()` twice; prints the time across each restart |
| `v` | print UTC now |
| `w` | **touch-wake loop**, backlight LEDC duty 0. Dark; a tap or BOOT wakes it and lights it for about 2 s, then it goes dark again. A 30 s timer wake stays dark. Send `q` right after a timer wake to quit |
| `W` | the same loop with LEDC detached and GPIO21 driven low (the D5 fallback) |
| `h` | 15 s awake touch poll (normal touch after the sleeps) |
| `d` | deep sleep 60 s (backlight pin held low), for the meter comparison; a tap (ext0) or the timer wakes it, which reboots |
| `r` | quiet restart: the backlight stays at 0 for 10 s after the boot (dark-room glow check) |
| `b` / `k` | bright idle (awake, backlight 255) / dark idle (awake, panel asleep, backlight 0) |

With no key for 20 s after boot, the spike starts `w` by itself. So the human checks need no terminal:
power the board and wait 20 s.

## Unattended

```sh
/opt/homebrew/Cellar/platformio/6.2.0_1/libexec/bin/python spikes/power-sleep/drive.py all   # or: pins proxy timer ntp phantom
```

Logs go to `spikes/power-sleep/logs/` (gitignored), host-timestamped.

## Human checks (the morning list)

1. **Touch wake 20/20**: flash, wait 20 s (or send `w`). Tap the dark screen 20 times, a few seconds
   apart. Each tap should light the screen with "TOUCH" and a counter. Pass: the serial line
   `loop confirm: ... forced=1` on 20/20 taps. `first_touched_as_is` is the library alone: mostly 0,
   with an occasional 1 from contact bounce.
2. **Finger held**: hold a finger on the dark screen for about 5 s. It wakes, and
   `loop held-phase: ... pressed_reads=N` shows N > 0, so the loop is alive and there is no interrupt storm.
3. **BOOT wake**: press BOOT on the dark screen. It shows "BOOT".
4. **Backlight dark at duty 0**: in a dark room, during `w`, look for any glow. Repeat with `W` (pin
   driven low). Read the meter in both.
5. **Dark current**: read the meter during `w` (light sleep, between taps) and during `d` (deep sleep).
   Also read it at `b` (bright idle) and `k` (dark idle, awake). Do this on USB and on the PKCELL module.
6. **Restart glow**: in a dark room, send `r`. Watch the screen from the restart until about 10 s later:
   it should stay fully dark (GPIO21 is driven low first; any glow is the bootloader float window).
   Then it lights.
7. **Power LED**: note whether the board has an always-on LED (red, near the USB socket).
