# pytest tools/fonts/test_gfxfont.py  (needs freetype-py; ROBOTO_DIR = folder with RobotoCondensed-*.ttf)
import math
import os

import freetype
import pytest

from gfxfont import EXTRAS, FIRST, LAST, TEXT, DIGITS, make_font

ttf_dir = os.environ.get("ROBOTO_DIR", "")
BOLD = os.path.join(ttf_dir, "RobotoCondensed-Bold.ttf")
pytestmark = pytest.mark.skipif(not os.path.exists(BOLD), reason="set ROBOTO_DIR")


def bits(bitmap, g):
    """The glyph's pixels as rows of 0/1."""
    out, n = [], g["offset"] * 8
    for y in range(g["h"]):
        row = []
        for x in range(g["w"]):
            row.append((bitmap[n >> 3] >> (7 - (n & 7))) & 1)
            n += 1
        out.append(row)
    return out


def test_pixels_only_on_or_off():
    bitmap, glyphs, _ = make_font(BOLD, 24, TEXT)
    total = 0
    for g in glyphs:
        assert g["offset"] == total  # each glyph starts on a byte, Adafruit order
        total += math.ceil(g["w"] * g["h"] / 8)
    assert len(bitmap) == total
    assert len(glyphs) == LAST - FIRST + 1


def test_exact_pixel_size():
    bitmap, glyphs, y_advance = make_font(BOLD, 24, TEXT)
    face = freetype.Face(BOLD)
    upm = face.units_per_EM
    os2_cap = 1456  # Roboto capHeight in font units (OS/2 sCapHeight)
    h = glyphs[ord("H") - FIRST]
    assert abs(h["h"] - round(os2_cap * 24 / upm)) <= 1
    assert abs(y_advance - math.ceil((face.ascender - face.descender) * 24 / upm)) <= 1
    # Vertical stem of 'H' is solid black over its full height: no gray, no gaps.
    rows = bits(bitmap, h)
    assert all(r[0] == 1 for r in rows) or all(r[1] == 1 for r in rows)


def test_requested_codepoints():
    _, glyphs, _ = make_font(BOLD, 24, TEXT)
    for cp, code in EXTRAS.items():
        g = glyphs[code - FIRST]
        assert g["w"] > 0 and g["h"] > 0, hex(cp)
    _, digits, _ = make_font(BOLD, 120, DIGITS)
    assert digits[ord("A") - FIRST]["w"] == 0  # not asked for: empty
    assert digits[ord("7") - FIRST]["w"] > 0
    assert digits[EXTRAS[0xB0] - FIRST]["w"] > 0


def test_advance_fits_uint8():
    _, glyphs, y_advance = make_font(BOLD, 120, DIGITS)
    assert all(0 <= g["xAdvance"] <= 255 for g in glyphs)
    assert all(-128 <= g["xOffset"] <= 127 and -128 <= g["yOffset"] <= 127 for g in glyphs)
    assert y_advance <= 255


BDF = os.path.join(os.environ.get("BDF_DIR", ""), "helvB14.bdf")


@pytest.mark.skipif(not os.path.exists(BDF), reason="set BDF_DIR")
def test_bdf_glyphs_copied_pixel_for_pixel():
    from gfxfont import make_font_bdf, read_bdf
    bitmap, glyphs, y_advance = make_font_bdf(BDF, TEXT)
    src = read_bdf(BDF)
    for ch in "Hg€°":
        cp = ord(ch)
        g = glyphs[EXTRAS.get(cp, cp) - FIRST]
        s = src["glyphs"][cp]
        assert (g["w"], g["h"], g["xAdvance"]) == (s["w"], s["h"], s["dwidth"])
        assert g["yOffset"] == -(s["h"] + s["yoff"])  # baseline-relative top
        assert bits(bitmap, g) == s["rows"]
    assert y_advance == src["ascent"] + src["descent"]
