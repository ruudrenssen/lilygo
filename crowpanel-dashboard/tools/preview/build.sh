#!/usr/bin/env bash
# Builds and runs the preview renderer on your computer: PNGs of the screen in
# several situations, and a check that no column draws outside its edges.
#   tools/preview/build.sh [path-to-Adafruit-GFX-Library] [output-dir]
# Needs a C++ compiler, Adafruit GFX and ArduinoJson (taken from .pio/libdeps
# after one `pio run`, or set ARDUINOJSON=/path/to/ArduinoJson/src).
# Converts the images to PNG when python3 with Pillow is available.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$here/../.."
shared="$root/../shared"
gfx="${1:-$root/.pio/libdeps/crowpanel/Adafruit GFX Library}"
out="${2:-$here/out}"
ajson="${ARDUINOJSON:-$root/.pio/libdeps/crowpanel/ArduinoJson/src}"
mkdir -p "$out"
c++ -std=gnu++17 -O1 -Wall -DARDUINO=10812 -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0 -I"$here/shim" -I"$gfx" -I"$root/src" -I"$shared/homemodel" -I"$ajson" \
    "$here/preview.cpp" "$root/src/ui.cpp" "$shared/homemodel/home_model.cpp" "$gfx/Adafruit_GFX.cpp" \
    -o "$out/preview" 2> >(grep -v "Adafruit_GFX.cpp\|glcdfont" >&2) || true
[ -x "$out/preview" ] || { echo "build failed"; exit 1; }
status=0
"$out/preview" "$out" || status=$?
if python3 -c "import PIL" 2>/dev/null; then
    python3 - "$out" <<'PY'
import glob, os, sys
from PIL import Image
for p in glob.glob(os.path.join(sys.argv[1], "*.pbm")):
    Image.open(p).save(p[:-4] + ".png")
PY
    echo "PNG files in $out"
fi
exit $status
