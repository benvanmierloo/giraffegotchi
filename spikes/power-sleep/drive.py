#!/usr/bin/env python3
"""Unattended host driver for the power-sleep spike (openspec power-saving 1.2 / 1.3).

Run with PlatformIO's Python (it ships pyserial):
  /opt/homebrew/Cellar/platformio/6.2.0_1/libexec/bin/python spikes/power-sleep/drive.py all

Tests: pins | proxy | timer | ntp | phantom | all.  Logs (host-timestamped) go to
spikes/power-sleep/logs/<test>.log (gitignored).

DTR/RTS on the CYD's auto-reset circuit (two transistors, as on the ESP32 DevKit):
  pyserial dtr/rts True = line asserted (low).  (dtr, rts):
    (F, F) idle  -> EN high, IO0 high
    (T, F)       -> IO0 LOW  (the "BOOT press")
    (F, T)       -> EN LOW   (reset)
    (T, T)       -> EN high, IO0 high (what a plain open leaves)
This driver never passes through (F, T) except to reset, and never resets while IO0 is held low
(that would boot into download mode).
"""
import os
import re
import sys
import time

import serial

PORT = "/dev/cu.usbserial-140"
HERE = os.path.dirname(os.path.abspath(__file__))
LOGDIR = os.path.join(HERE, "logs")


class Dev:
    def __init__(self, name, dtr=False, rts=False):
        os.makedirs(LOGDIR, exist_ok=True)
        self.log = open(os.path.join(LOGDIR, name + ".log"), "w")
        self.t0 = time.time()
        self.buf = b""
        self.lines = []  # (host_t, text)
        self.cursor = 0  # wait() scans from here
        self.s = None
        self.open(dtr, rts)

    def note(self, msg):
        t = time.time() - self.t0
        line = f"{t:9.3f} HOST {msg}"
        print(line)
        self.log.write(line + "\n")
        self.log.flush()

    def open(self, dtr=False, rts=False):
        s = serial.Serial()
        s.port = PORT
        s.baudrate = 115200
        s.timeout = 0.05
        s.dtr = dtr  # applied by pyserial right after the OS open
        s.rts = rts
        s.open()
        self.s = s
        self.note(f"port opened (preset dtr={dtr} rts={rts})")

    def close(self):
        self.pump(0.05)
        self.s.close()
        self.s = None
        self.note("port closed")

    def set(self, dtr=None, rts=None):
        if dtr is not None:
            self.s.dtr = dtr
        if rts is not None:
            self.s.rts = rts
        self.note(f"lines dtr={self.s.dtr} rts={self.s.rts}")

    def reset(self):
        # from (F,F): pulse RTS (EN low) with DTR released (IO0 high)
        self.set(dtr=False)
        self.set(rts=True)
        time.sleep(0.15)
        self.set(rts=False)

    def pump(self, seconds):
        end = time.time() + seconds
        new = []
        while time.time() < end:
            if not self.s:
                time.sleep(0.05)
                continue
            chunk = self.s.read(4096)
            if not chunk:
                continue
            self.buf += chunk
            while b"\n" in self.buf:
                raw, self.buf = self.buf.split(b"\n", 1)
                text = raw.decode("utf-8", "replace").rstrip("\r")
                t = time.time() - self.t0
                self.lines.append((t, text))
                new.append((t, text))
                out = f"{t:9.3f} {text}"
                print(out)
                self.log.write(out + "\n")
                self.log.flush()
        return new

    def wait(self, pattern, timeout):
        """First line matching pattern since the last match/send (lines already pumped count)."""
        rx = re.compile(pattern)
        end = time.time() + timeout
        while True:
            while self.cursor < len(self.lines):
                t, text = self.lines[self.cursor]
                self.cursor += 1
                if rx.search(text):
                    return t, text
            if time.time() >= end:
                break
            self.pump(0.1)
        self.note(f"TIMEOUT waiting for /{pattern}/")
        return None, None

    def send(self, chars):
        self.cursor = len(self.lines)
        self.s.write(chars.encode())
        self.note(f"sent {chars!r}")

    def boot(self):
        self.cursor = len(self.lines)
        self.reset()
        t, _ = self.wait(r"\[spike\] build", 8)
        self.wait(r"\[spike\] no key for 20 s", 15)
        return t


def t_pins():
    d = Dev("pins")
    d.boot()
    d.send("p")
    d.wait(r"pins: monitoring", 3)
    d.pump(2)
    d.set(dtr=True)            # (T,F): expect IO0 low
    d.pump(2)
    d.set(dtr=False)           # (F,F)
    d.pump(2)
    d.set(dtr=True)            # via (T,F) ...
    d.set(rts=True)            # ... to (T,T): expect IO0 high again
    d.pump(2)
    d.set(rts=False)           # (T,F)
    d.set(dtr=False)           # (F,F)
    d.pump(2)
    for _ in range(5):         # short DTR pulses (a BOOT "tap")
        d.set(dtr=True)
        time.sleep(0.1)
        d.set(dtr=False)
        time.sleep(0.3)
    d.wait(r"pins done", 15)
    d.s.close()


def t_proxy():
    d = Dev("proxy")
    for v in ("1", "2"):
        d.boot()
        d.send("g" + v)
        t, _ = d.wait(r"proxy sleeping", 5)
        d.pump(3)
        d.set(dtr=True)        # IO0 low = "finger down", held 2.5 s
        d.pump(2.5)
        d.set(dtr=False)
        t, _ = d.wait(rf"proxy g{v} done", 25)
        if t is None:
            d.note(f"g{v}: no 'done' line -> hang (storm?)")
        d.pump(1)
    d.s.close()


def t_timer():
    d = Dev("timer")
    d.boot()
    d.send("t")
    d.wait(r"timer cycles done", 60)
    d.send("T")
    ta, _ = d.wait(r"long sleeping", 5)
    tb, text = d.wait(r"long #1 wake", 75)
    if ta is not None and tb is not None:
        m = re.search(r"esp_timer \+(\d+) us", text)
        dev_ms = int(m.group(1)) / 1000 if m else float("nan")
        host_ms = (tb - ta) * 1000
        d.note(f"long sleep: host wall {host_ms:.0f} ms vs device esp_timer {dev_ms:.0f} ms "
               f"(device-host {dev_ms - host_ms:+.0f} ms, {100 * (dev_ms - host_ms) / host_ms:+.2f} %)")
    d.pump(2)
    d.s.close()


def t_ntp():
    d = Dev("ntp")
    d.boot()
    d.send("n")
    ta, _ = d.wait(r"restart now reason=1", 45)
    tb, _ = d.wait(r"time-across-restart reason=1", 10)
    tc, _ = d.wait(r"time-across-restart reason=3", 10)
    if ta is not None and tb is not None:
        d.note(f"host wall from 'restart now' to first marker read: {(tb - ta) * 1000:.0f} ms")
    d.wait(r"no key for 20 s", 15)
    # light sleep with a known clock: compare the device's UTC with the host's (NTP-synced) clock
    def offset():
        d.send("v")
        t, text = d.wait(r"\] now utc=", 3)
        host = d.t0 + t
        m = re.search(r"utc=(\d+)\.(\d+)", text)
        dev = int(m.group(1)) + int(m.group(2)) / 1e6
        d.note(f"device utc - host utc = {(dev - host) * 1000:+.0f} ms (host stamp includes ~0-50 ms read latency)")
        return dev - host
    o0 = offset()
    d.send("L")
    d.wait(r"long sleeping", 5)
    d.wait(r"long #1 wake", 330)
    d.pump(1)
    o1 = offset()
    d.note(f"clock drift across a 300 s light sleep: {(o1 - o0) * 1000:+.0f} ms ({(o1 - o0) / 300 * 100:+.3f} %)")
    # an EN reset (the RTS pulse) = chip power-on reset: is the time gone?
    d.boot()
    d.pump(1)
    d.s.close()


def t_phantom():
    """Does opening/closing the port wake (or reset) a sleeping board? Each wake line carries its
    slept time and uptime, so a wake at a close/open instant shows up as a short 'slept'.
    Caveat: in the 2026-12-04 run, steps 2-3 landed while the board was awake (its post-wake window),
    so they show a rejected sleep (err 259) rather than wake=gpio. The clean evidence for the DTR
    BOOT wake is `serial:capture --boot` (measurements.md section 4)."""
    d = Dev("phantom")
    d.boot()                       # ends in (F,F)
    d.pump(1)
    d.set(dtr=True)                # (T,F) briefly, board awake at the menu: harmless
    d.set(rts=True)                # (T,T): the state a plain open leaves
    d.send("w")
    d.wait(r"loop sleeping #1", 5)
    # 1) close from (T,T), reopen with the defaults (T,T), while asleep
    for i in range(3):
        d.close()
        time.sleep(4)
        d.open(dtr=True, rts=True)
        d.pump(6)
    # 2) from (T,T), drop RTS only -> (T,F): IO0 low while asleep = a BOOT wake?
    d.set(rts=False)
    d.pump(1.0)
    d.set(dtr=False)               # (F,F)
    d.wait(r"loop sleeping", 10)
    d.pump(2)
    # 3) DTR pulse from (F,F) while asleep: the recommended BOOT stand-in
    d.set(dtr=True)
    time.sleep(0.3)
    d.set(dtr=False)
    d.wait(r"loop sleeping", 10)
    d.pump(2)
    # 4) close from (F,F), reopen with the defaults (T,T), while asleep
    d.close()
    time.sleep(4)
    d.open(dtr=True, rts=True)
    d.pump(6)
    # 5) close, reopen with dtr/rts preset False (pyserial clears DTR first after the OS asserts both)
    d.close()
    time.sleep(4)
    d.open(dtr=False, rts=False)
    d.pump(6)
    d.s.close()


TESTS = {"pins": t_pins, "proxy": t_proxy, "timer": t_timer, "ntp": t_ntp, "phantom": t_phantom}

if __name__ == "__main__":
    names = sys.argv[1:] or ["all"]
    if names == ["all"]:
        names = list(TESTS)
    for n in names:
        print(f"\n===== {n} =====")
        TESTS[n]()
