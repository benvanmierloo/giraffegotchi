#!/usr/bin/env python3
"""Time-bounded serial capture for unattended on-device checks.

`bun monitor` never exits; this does. It optionally resets the board (EN via RTS),
captures N seconds of output, and can send DEBUG_KEYS characters at given times.

  bun run serial:capture -- --seconds 40 --reset
  bun run serial:capture -- --seconds 60 --reset --keys "10:f,12:d,15:h"

Exit code 1 if the log shows a crash signature (panic, [lv-assert], abort, boot loop).
Run with PlatformIO's Python (it ships pyserial); the bun script does that.
"""
import argparse
import re
import sys
import time

import serial  # pyserial (bundled with PlatformIO)

CRASH = re.compile(r"Guru Meditation|\[lv-assert\]|abort\(\)|Backtrace:|assert failed|Stack smashing|rst:0x[0-9a-f]+ \((?!POWERON)")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="/dev/cu.usbserial-140")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--seconds", type=float, default=30)
    ap.add_argument("--reset", action="store_true", help="pulse EN (RTS) before capturing")
    ap.add_argument("--keys", default="", help="comma list of t:chars, e.g. '10:f,12:dd'")
    ap.add_argument("--out", default="", help="also write the log to this file")
    a = ap.parse_args()

    sched = []
    for item in filter(None, a.keys.split(",")):
        t, chars = item.split(":", 1)
        sched.append((float(t), chars))
    sched.sort()

    s = serial.Serial(a.port, a.baud, timeout=0.1)
    if a.reset:
        s.dtr = False
        s.rts = True
        time.sleep(0.15)
        s.rts = False
    start = time.time()
    buf = bytearray()
    boots = 0
    try:
        while (el := time.time() - start) < a.seconds:
            while sched and sched[0][0] <= el:
                _, chars = sched.pop(0)
                s.write(chars.encode())
                sys.stdout.write(f"\n>>> sent {chars!r} at {el:.1f}s\n")
            chunk = s.read(4096)
            if chunk:
                buf += chunk
                sys.stdout.write(chunk.decode("utf-8", "replace"))
                sys.stdout.flush()
    finally:
        s.close()
    text = buf.decode("utf-8", "replace")
    if a.out:
        with open(a.out, "w") as f:
            f.write(text)
    boots = len(re.findall(r"rst:0x", text))
    bad = CRASH.search(text)
    print(f"\n=== captured {len(text)} chars in {a.seconds:.0f}s; boots={boots}; crash={'YES: ' + bad.group(0) if bad else 'no'}")
    return 1 if bad or boots > (1 if a.reset else 0) else 0


if __name__ == "__main__":
    sys.exit(main())
