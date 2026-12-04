"""PlatformIO pre-build hook: inject .env values as -D build flags (developer seed).

.env is a DEVELOPER SEED (first-time-setup D16): WIFI_SSID, WIFI_PW, TZ, LAT, LON
(+ optional CHILD_NAME, BIRTHDAY=YYYY-MM-DD, LANG=nl|en) become SEED_* macros, and
SETUP_SKIP=1 makes the firmware write them as complete settings when NVS has none
(so a dev board boots straight into the pet). The `gift` env injects NOTHING: a gift
build must never carry the developer's Wi-Fi password. Missing .env is non-fatal.
"""
Import("env")
import os

if env["PIOENV"] == "gift":
    print("load_env.py: env:gift - no .env values used (no seed, no credentials in the binary)")
else:
    STRINGS = ("WIFI_SSID", "WIFI_PW", "TZ", "CHILD_NAME", "BIRTHDAY", "LANG")  # C-string quoting
    NUMBERS = ("LAT", "LON")
    env_path = os.path.join(env.subst("$PROJECT_DIR"), ".env")
    if os.path.exists(env_path):
        with open(env_path) as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith("#") or "=" not in line:
                    continue
                key, val = line.split("=", 1)
                key = key.strip()
                val = val.strip().strip('"').strip("'")
                if key in STRINGS:
                    env.Append(CPPDEFINES=[("SEED_" + key, env.StringifyMacro(val))])
                elif key in NUMBERS:
                    env.Append(CPPDEFINES=[("SEED_" + key, val)])
                elif key == "SETUP_SKIP":
                    env.Append(CPPDEFINES=[("SETUP_SKIP", val)])
    else:
        print("load_env.py: no .env found - using firmware fallbacks")
