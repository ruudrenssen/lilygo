#!/usr/bin/env bash
# Builds and runs the preview renderer on your computer.
#   tools/preview/build.sh [path-to-LilyGo-EPD47] [output-dir]
# Needs a C/C++ compiler and zlib headers. Converts the images to PNG when
# python3 with Pillow is available.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$here/../.."
epd="${1:-$root/.pio/libdeps/t5-s3/LilyGo-EPD47}"
out="${2:-$here/out}"
shim="$root/../home-dashboard/tools/preview/shim" # stands in for the panel driver
mkdir -p "$out"
# font.c uses malloc without including stdlib.h, which newer compilers (macOS clang) reject.
cc -c -O1 -w -include stdlib.h -I"$shim" -I"$epd/src" "$epd/src/font.c" -o "$out/font.o"
cc -c -O1 -I"$shim" -I"$epd/src" "$shim/epd_host.c" -o "$out/epd_host.o"
c++ -std=gnu++17 -O1 -Wall -I"$shim" -I"$epd/src" -I"$root/src" -I"$root/lib/morse" -I"$root/../shared/homemodel" \
    "$here/preview.cpp" "$root/src/ui.cpp" "$root/src/layout.cpp" "$root"/lib/morse/*.cpp \
    "$out/font.o" "$out/epd_host.o" -lz -o "$out/preview"
"$out/preview" "$out"
if python3 -c "import PIL" 2>/dev/null; then
    python3 - "$out" <<'PY'
import glob, os, sys
from PIL import Image
for p in glob.glob(os.path.join(sys.argv[1], "*.pgm")):
    Image.open(p).save(p[:-4] + ".png")
PY
    echo "PNG files in $out"
fi
