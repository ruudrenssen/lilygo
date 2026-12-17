#!/usr/bin/env bash
# Renders the Lucide weather icons (shared with home-dashboard) to 1-bit
# src/weather_icons.h at the size the screen shows them.
#   tools/icons/make-icons.sh [size] [line-px]
# Needs Node with Playwright, and Python with Pillow.
set -euo pipefail
size="${1:-136}"; line="${2:-6}"
here="$(cd "$(dirname "$0")" && pwd)"
lucide="$here/../../../home-dashboard/tools/icons"
out="$here/out"; mkdir -p "$out"
# Lucide draws on a 24-unit grid: this stroke gives lines of about $line pixels.
stroke=$(python3 -c "print(round($line * 24 / $size, 3))")
node "$lucide/render.js" "$out" "$size" "$stroke"
python3 "$here/to_header_1bit.py" "$out" "$here/../../src/weather_icons.h" "$out/sheet.png"
