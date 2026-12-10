#!/usr/bin/env bash
# Builds and runs the host-side preview renderer.
#   tools/preview/build.sh [path-to-LilyGo-EPD47] [output-dir]
# Needs a C/C++ compiler, zlib headers, and ArduinoJson (taken from .pio/libdeps
# after one `pio run`, or set ARDUINOJSON=/path/to/ArduinoJson/src).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$here/../.."
epd="${1:-$root/.pio/libdeps/t5-s3/LilyGo-EPD47}"
out="${2:-$here/out}"
ajson="${ARDUINOJSON:-$root/.pio/libdeps/t5-s3/ArduinoJson/src}"
mkdir -p "$out"
cc -c -O1 -w -I"$here/shim" -I"$epd/src" "$epd/src/font.c" -o "$out/font.o"
cc -c -O1 -I"$here/shim" -I"$epd/src" "$here/shim/epd_host.c" -o "$out/epd_host.o"
c++ -std=gnu++17 -O1 -Wall -I"$here/shim" -I"$epd/src" -I"$root/src" -I"$root/lib/nasmodel" -I"$ajson" \
    "$here/preview.cpp" "$root/src/ui.cpp" "$root/lib/nasmodel/nas_model.cpp" \
    "$out/font.o" "$out/epd_host.o" -lz -o "$out/preview"
"$out/preview" "$out"
