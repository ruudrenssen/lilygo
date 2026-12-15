#!/usr/bin/env bash
# Regenerates src/fonts/*.h with LilyGo-EPD47's scripts/fontconvert.py.
# The bundled LilyGo fonts are ASCII only; these add the degree sign and the
# euro sign, and a very large digits-only font for the date and temperature.
#
#   tools/fonts/make-fonts.sh <path-to-LilyGo-EPD47> <path-to-Roboto-ttf-folder>
#
# Needs python3 with freetype-py (pip install freetype-py). Roboto (Apache 2.0):
# https://github.com/googlefonts/roboto/releases (roboto-unhinted.zip).
# The big digits use RobotoCondensed-Bold.ttf from the same release.
set -euo pipefail
epd="$1"; ttf="$2"
here="$(cd "$(dirname "$0")" && pwd)"; out="$here/../../src/fonts"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT

# fontconvert.py hard-codes the code point ranges; swap them per font.
gen() { # name size ttf "intervals python list"
    sed "/^intervals = \[/,/^\]/c\\intervals = $4" "$epd/scripts/fontconvert.py" > "$tmp/fc.py"
    python3 "$tmp/fc.py" "$1" "$2" "$ttf/$3" --compress > "$out/$(echo "$1" | tr 'A-Z' 'a-z').h"
    echo "wrote src/fonts/$(echo "$1" | tr 'A-Z' 'a-z').h"
}

text='[(32, 126), (0xB0, 0xB0), (0xB7, 0xB7), (0x2013, 0x2013), (0x20AC, 0x20AC)]'
digits='[(32, 32), (45, 45), (48, 57), (0xB0, 0xB0)]'
# Sizes are points at the panel's ~150 dpi (1 pt = 2.08 px), measured from Rudy's design.
gen Text6 6 Roboto-Regular.ttf "$text"            # bijgewerkt + status line
gen Text16 16 Roboto-Regular.ttf "$text"          # messages
gen Text16b 16 Roboto-Bold.ttf "$text"            # internet badge
gen Text28 28 Roboto-Regular.ttf "$text"          # messages
gen Cond9 9 RobotoCondensed-Regular.ttf "$text"   # chart hours
gen Cond11 11 RobotoCondensed-Regular.ttf "$text" # agenda days, min/max, price range
gen Cond15b 15 RobotoCondensed-Bold.ttf "$text"   # place
gen Cond17b 17 RobotoCondensed-Bold.ttf "$text"   # agenda items, month
gen Cond22b 22 RobotoCondensed-Bold.ttf "$text"   # current price
gen Digits52 52 RobotoCondensed-Bold.ttf "$digits" # temperature
gen Digits78 78 RobotoCondensed-Bold.ttf "$digits" # day of the month
