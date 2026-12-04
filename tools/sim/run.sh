#!/bin/sh
# Configure (first time), build, and run the desktop simulator. Every argument
# goes to pet_sim, so:  bun run sim -- --shot /tmp/p.png --emotion sick
# Build output goes to stderr; pet_sim's own output stays on stdout.
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
B="$ROOT/tools/sim/build"
if [ ! -f "$B/CMakeCache.txt" ]; then
  cmake -S "$ROOT/tools/sim" -B "$B" -DCMAKE_BUILD_TYPE=Release >&2
fi
cmake --build "$B" -j >&2
exec "$B/pet_sim" "$@"
