#!/bin/sh
# Regenerate src/ui/fonts/fredoka_{12,14,20}.c from the vendored Fredoka SemiBold
# (candy-redesign D2). Needs network once for `bunx lv_font_conv`; the generated
# files are committed, so a normal build needs no Node tooling.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
RANGES=$(sed -n 's/^#define FONT_RANGES "\(.*\)"/\1/p' src/core/font_range.h)
[ -n "$RANGES" ] || { echo "FONT_RANGES not found in src/core/font_range.h" >&2; exit 1; }
mkdir -p src/ui/fonts
for N in 12 14 20; do
  bunx lv_font_conv --font assets/fonts/Fredoka-SemiBold.ttf -r "$RANGES" \
    --size $N --bpp 4 --no-compress --format lvgl --lv-include lvgl.h \
    --lv-font-name fredoka_$N -o src/ui/fonts/fredoka_$N.c
done
echo "wrote src/ui/fonts/fredoka_{12,14,20}.c  (ranges $RANGES)"
