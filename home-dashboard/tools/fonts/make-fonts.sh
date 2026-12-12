#!/usr/bin/env bash
# Regenerates src/fonts/*.h with LilyGo-EPD47's scripts/fontconvert.py.
# The bundled LilyGo fonts are ASCII only; these add the degree sign and the
# euro sign, and a very large digits-only font for the date and temperature.
#
#   tools/fonts/make-fonts.sh <path-to-LilyGo-EPD47> <path-to-Roboto-ttf-folder>
#
# Needs python3 with freetype-py (pip install freetype-py). Roboto (Apache 2.0):
# https://github.com/googlefonts/roboto/releases (roboto-unhinted.zip).
# The big digits use Roboto Condensed Black (OFL), made from the variable font
# in google/fonts (ofl/robotocondensed) with fontTools:
#   python3 -m fontTools.varLib.instancer 'RobotoCondensed[wght].ttf' wght=900 \
#       -o <ttf-folder>/RobotoCondensed-Black.ttf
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

text='[(32, 126), (0xB0, 0xB0), (0xB7, 0xB7), (0x20AC, 0x20AC)]'
gen Text9 9 Roboto-Regular.ttf "$text"
gen Text12 12 Roboto-Regular.ttf "$text"
gen Text12b 12 Roboto-Bold.ttf "$text"
gen Text16 16 Roboto-Regular.ttf "$text"
gen Text16b 16 Roboto-Bold.ttf "$text"
gen Text28 28 Roboto-Regular.ttf "$text"
gen Digits84 84 RobotoCondensed-Black.ttf '[(32, 32), (45, 45), (48, 57), (0xB0, 0xB0)]'
