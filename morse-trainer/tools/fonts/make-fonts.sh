#!/usr/bin/env bash
# Regenerates src/fonts/*.h with LilyGo-EPD47's scripts/fontconvert.py.
#
#   tools/fonts/make-fonts.sh <path-to-LilyGo-EPD47> <path-to-Roboto-ttf-folder>
#
# Needs python3 with freetype-py (pip install freetype-py). Roboto (Apache 2.0):
# https://github.com/googlefonts/roboto-2/releases (roboto-unhinted.zip).
set -euo pipefail
epd="$1"; ttf="$2"
here="$(cd "$(dirname "$0")" && pwd)"; out="$here/../../src/fonts"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT

# fontconvert.py hard-codes the code point ranges; swap them per font.
gen() { # name size ttf "intervals python list"
    local file="$out/$(echo "$1" | tr 'A-Z' 'a-z').h"
    sed "/^intervals = \[/,/^\]/c\\intervals = $4" "$epd/scripts/fontconvert.py" > "$tmp/fc.py"
    python3 "$tmp/fc.py" "$1" "$2" "$ttf/$3" --compress > "$file"
    # GFXfont.advance_y (line height) is a uint8_t; past 255 it does not compile.
    # It is only used for newlines, which the trainer never draws.
    python3 - "$file" <<'PY'
import re, sys
p = sys.argv[1]; s = open(p).read()
s = re.sub(r"(\n    1,\n    )(\d+)(,\n)", lambda m: m.group(1) + str(min(255, int(m.group(2)))) + m.group(3), s)
open(p, "w").write(s)
PY
    echo "wrote src/fonts/$(basename "$file")"
}

text='[(32, 126)]'
letters='[(48, 57), (65, 90)]'
# Sizes are points at the panel's ~150 dpi (1 pt = 2.08 px).
gen Text13 13 Roboto-Regular.ttf "$text"    # notes
gen Text16 16 Roboto-Regular.ttf "$text"    # body
gen Text16b 16 Roboto-Bold.ttf "$text"      # buttons
gen Text24b 24 Roboto-Bold.ttf "$text"      # titles, the letter grid
gen Letter110 110 Roboto-Bold.ttf "$letters" # the letter it's about
