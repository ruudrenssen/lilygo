#!/usr/bin/env python3
"""Writes an Adafruit GFXfont header with pure black-and-white glyphs.

    gfxfont.py <font.ttf> <Name> <pixels> text|digits > Name.h

The font is rendered at exactly <pixels> per em (not points), with FreeType's
monochrome hinting, so stems land on whole pixels and nothing is gray. Draw it
at that size only: never scale it.

Glyphs cover 32..130. 32..126 are ASCII; the few non-ASCII characters the
dashboard needs sit at 127.. (EXTRAS) and ui.cpp maps UTF-8 onto them.
Characters not asked for (the digits font) are empty glyphs.
"""
import math
import sys

import freetype

FIRST, LAST = 32, 130
# Unicode code point -> glyph code in the font.
EXTRAS = {0xB0: 127, 0xB7: 128, 0x2013: 129, 0x20AC: 130}  # ° · – €
TEXT = list(range(32, 127)) + list(EXTRAS)
DIGITS = [32, 45] + list(range(48, 58)) + [0xB0]  # ' ', '-', 0-9, °


def make_font(ttf, px, codepoints):
    """Returns (bitmap bytes, glyph dicts for FIRST..LAST, yAdvance)."""
    face = freetype.Face(ttf)
    face.set_pixel_sizes(0, px)
    wanted = {}
    for cp in codepoints:
        wanted[EXTRAS.get(cp, cp)] = cp
    flags = freetype.FT_LOAD_RENDER | freetype.FT_LOAD_TARGET_MONO
    bitmap, glyphs = bytearray(), []
    for code in range(FIRST, LAST + 1):
        g = dict(offset=len(bitmap), w=0, h=0, xAdvance=0, xOffset=0, yOffset=0)
        if code in wanted:
            face.load_char(wanted[code], flags)
            s = face.glyph
            b = s.bitmap
            g.update(w=b.width, h=b.rows, xAdvance=(s.advance.x + 32) >> 6,
                     xOffset=s.bitmap_left, yOffset=-s.bitmap_top)
            acc, n = 0, 0
            for y in range(b.rows):
                for x in range(b.width):
                    on = (b.buffer[y * b.pitch + (x >> 3)] >> (7 - (x & 7))) & 1
                    acc = (acc << 1) | on
                    n += 1
                    if n == 8:
                        bitmap.append(acc)
                        acc, n = 0, 0
            if n:
                bitmap.append(acc << (8 - n))
        glyphs.append(g)
    y_advance = math.ceil(face.size.height / 64)
    return bytes(bitmap), glyphs, y_advance


def header(name, px, ttf, bitmap, glyphs, y_advance):
    assert len(bitmap) < 65536, "bitmapOffset is 16 bits"
    out = [f"// {name}: {ttf.split('/')[-1]} at {px} px, 1 bit, by tools/fonts/gfxfont.py. Do not edit.",
           "#pragma once", "#include <Adafruit_GFX.h>", "",
           f"const uint8_t {name}Bitmaps[] PROGMEM = {{"]
    for i in range(0, len(bitmap), 16):
        out.append("    " + ", ".join(f"0x{v:02X}" for v in bitmap[i:i + 16]) + ",")
    out += ["};", "", f"const GFXglyph {name}Glyphs[] PROGMEM = {{"]
    for code, g in zip(range(FIRST, LAST + 1), glyphs):
        c = chr(code) if 33 <= code < 127 and chr(code) not in "\\'" else ""
        out.append(f"    {{{g['offset']}, {g['w']}, {g['h']}, {g['xAdvance']}, {g['xOffset']}, {g['yOffset']}}}, // {code} {c}")
    out += ["};", "", f"const GFXfont {name} PROGMEM = {{(uint8_t *){name}Bitmaps, (GFXglyph *){name}Glyphs, {FIRST}, {LAST}, {min(255, y_advance)}}};", ""]
    return "\n".join(out)


if __name__ == "__main__":
    ttf, name, px, kind = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
    bm, gl, ya = make_font(ttf, px, TEXT if kind == "text" else DIGITS)
    for g in gl:
        assert 0 <= g["xAdvance"] <= 255 and -128 <= g["xOffset"] <= 127 and -128 <= g["yOffset"] <= 127, (name, g)
    sys.stdout.write(header(name, px, ttf, bm, gl, ya))
