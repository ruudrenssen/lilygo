#!/usr/bin/env bash
# Regenerates src/fonts/*.h: 1-bit Roboto Condensed, each at the exact pixel
# size it is drawn at (the panel has no gray, so no anti-aliasing).
#
#   tools/fonts/make-fonts.sh <folder with RobotoCondensed-*.ttf>
#
# Needs python3 with freetype-py (pip install freetype-py). Roboto (Apache 2.0):
# https://github.com/googlefonts/roboto/releases (roboto-unhinted.zip).
set -euo pipefail
ttf="$1"
here="$(cd "$(dirname "$0")" && pwd)"; out="$here/../../src/fonts"
mkdir -p "$out"
gen() { # Name px file text|digits
    python3 "$here/gfxfont.py" "$ttf/$3" "$1" "$2" "$4" > "$out/$1.h"
    echo "wrote src/fonts/$1.h"
}
# Name        px   font                          use
gen CondB13   13   RobotoCondensed-Bold.ttf  text    # first agenda day
gen CondL13   13   RobotoCondensed-Light.ttf text    # other agenda days
gen CondB28   28   RobotoCondensed-Bold.ttf  text    # agenda items
gen CondB24   24   RobotoCondensed-Bold.ttf  text    # date line, internet badge
gen CondL16   16   RobotoCondensed-Light.ttf text    # place, min/max, bijgewerkt, price range
gen CondB12   12   RobotoCondensed-Bold.ttf  text    # chart hours, "+2"
gen CondB32   32   RobotoCondensed-Bold.ttf  text    # current price, messages
gen DigitsB120 120 RobotoCondensed-Bold.ttf  digits  # temperature
gen DigitsB88 88   RobotoCondensed-Bold.ttf  digits  # temperature when 120 doesn't fit (-12°)
