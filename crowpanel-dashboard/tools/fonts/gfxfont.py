#!/usr/bin/env python3
"""Writes an Adafruit GFXfont header with pure black-and-white glyphs.

    gfxfont.py <font.ttf> <Name> <pixels> text|digits > Name.h
    gfxfont.py <font.bdf> <Name> -        text|digits > Name.h

A .ttf is rendered at exactly <pixels> per em (not points), with FreeType's
monochrome hinting, so stems land on whole pixels and nothing is gray. Used for
the big temperature digits, where that works well.

A .bdf is a bitmap font drawn by hand for one pixel size (the X11 Adobe
Helvetica fonts, via u8g2's tools/font/bdf): its pixels are copied as they are.
Used for all text, because outline fonts don't come out clean at small sizes.
Either way: draw a font at its own size only, never scaled.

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


def read_bdf(path):
    """Parses a BDF file: {'ascent', 'descent', 'glyphs': {cp: {w, h, xoff, yoff, dwidth, rows}}}."""
    font = {"glyphs": {}}
    cur, rows, in_bitmap = None, None, False
    for line in open(path, encoding="latin-1"):
        p = line.split()
        if not p:
            continue
        key = p[0]
        if key == "FONT_ASCENT":
            font["ascent"] = int(p[1])
        elif key == "FONT_DESCENT":
            font["descent"] = int(p[1])
        elif key == "STARTCHAR":
            cur = {}
        elif key == "ENCODING":
            cur["cp"] = int(p[1])
        elif key == "DWIDTH":
            cur["dwidth"] = int(p[1])
        elif key == "BBX":
            cur["w"], cur["h"], cur["xoff"], cur["yoff"] = map(int, p[1:5])
        elif key == "BITMAP":
            in_bitmap, rows = True, []
        elif key == "ENDCHAR":
            in_bitmap = False
            cur["rows"] = rows
            if cur.get("cp", -1) >= 0:
                font["glyphs"][cur["cp"]] = cur
        elif in_bitmap:
            v = int(key, 16)
            nbits = len(key) * 4
            rows.append([(v >> (nbits - 1 - x)) & 1 for x in range(cur["w"])])
    return font


def make_font_bdf(path, codepoints):
    """Same result as make_font, from a hand-drawn bitmap font."""
    font = read_bdf(path)
    wanted = {EXTRAS.get(cp, cp): cp for cp in codepoints}
    bitmap, glyphs = bytearray(), []
    for code in range(FIRST, LAST + 1):
        g = dict(offset=len(bitmap), w=0, h=0, xAdvance=0, xOffset=0, yOffset=0)
        s = font["glyphs"].get(wanted.get(code, -1))
        if s:
            g.update(w=s["w"], h=s["h"], xAdvance=s["dwidth"], xOffset=s["xoff"], yOffset=-(s["h"] + s["yoff"]))
            acc, n = 0, 0
            for row in s["rows"]:
                for on in row:
                    acc = (acc << 1) | on
                    n += 1
                    if n == 8:
                        bitmap.append(acc)
                        acc, n = 0, 0
            if n:
                bitmap.append(acc << (8 - n))
        glyphs.append(g)
    return bytes(bitmap), glyphs, font["ascent"] + font["descent"]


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
    ttf, name, px, kind = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
    cps = TEXT if kind == "text" else DIGITS
    if ttf.endswith(".bdf"):
        bm, gl, ya = make_font_bdf(ttf, cps)
        px = "its own"
    else:
        bm, gl, ya = make_font(ttf, int(px), cps)
    for g in gl:
        assert 0 <= g["xAdvance"] <= 255 and -128 <= g["xOffset"] <= 127 and -128 <= g["yOffset"] <= 127, (name, g)
    sys.stdout.write(header(name, px, ttf, bm, gl, ya))
