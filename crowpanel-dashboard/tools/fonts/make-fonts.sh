#!/usr/bin/env bash
# Regenerates src/fonts/*.h: 1-bit fonts, each made for the one pixel size it
# is drawn at (the panel has no gray, so no anti-aliasing and no scaling).
#
#   tools/fonts/make-fonts.sh <folder with RobotoCondensed-Bold.ttf> <folder with helv*.bdf>
#
# Text: X11 Adobe Helvetica bitmap fonts (100 dpi), hand-drawn per pixel size, so
# small text stays clean. BDF files: https://github.com/olikraus/u8g2/tree/master/tools/font/bdf
# Big temperature digits: Roboto Condensed Bold (Apache 2.0) rendered by FreeType
# at an exact pixel size (needs python3 with freetype-py), from
# https://github.com/googlefonts/roboto/releases (roboto-unhinted.zip).
set -euo pipefail
ttf="$1"; bdf="$2"
here="$(cd "$(dirname "$0")" && pwd)"; out="$here/../../src/fonts"
mkdir -p "$out"
gen() { # Name px|- file text|digits
    case "$3" in *.bdf) src="$bdf/$3" ;; *) src="$ttf/$3" ;; esac
    python3 "$here/gfxfont.py" "$src" "$1" "$2" "$4" > "$out/$1.h"
    echo "wrote src/fonts/$1.h"
}
# Name         px   font                      use
gen HelvR14    -    helvR10.bdf               text    # other agenda days, "nog niet bekend"
gen HelvB14    -    helvB10.bdf               text    # first agenda day, chart hours, "+2"
gen HelvR17    -    helvR12.bdf               text    # place + min/max, bijgewerkt, price range
gen HelvB20    -    helvB14.bdf               text    # date line, internet badge
gen HelvB25    -    helvB18.bdf               text    # agenda items
gen HelvB34    -    helvB24.bdf               text    # current price, message titles
gen DigitsB120 120  RobotoCondensed-Bold.ttf  digits  # temperature
gen DigitsB88  88   RobotoCondensed-Bold.ttf  digits  # temperature when 120 doesn't fit (-12°)
