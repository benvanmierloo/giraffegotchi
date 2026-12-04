"""Pre-build hook: inject the repo root's .env WiFi credentials as SPIKE_WIFI_SSID / SPIKE_WIFI_PW.

Same mechanism as tools/load_env.py, but reads ../../.env (this project lives in spikes/power-sleep).
The values are never printed. Missing .env -> the NTP test reports "no credentials".
"""
Import("env")
import os

path = os.path.normpath(os.path.join(env.subst("$PROJECT_DIR"), "..", "..", ".env"))
found = []
if os.path.exists(path):
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#") or "=" not in line:
                continue
            key, val = line.split("=", 1)
            key, val = key.strip(), val.strip().strip('"').strip("'")
            if key in ("WIFI_SSID", "WIFI_PW"):
                env.Append(CPPDEFINES=[("SPIKE_" + key, env.StringifyMacro(val))])
                found.append(key)
print("env_flags.py: injected", ", ".join(found) if found else "nothing (no .env)")
