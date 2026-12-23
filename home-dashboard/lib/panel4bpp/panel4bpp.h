// Converts a framebuffer from LilyGo-EPD47's 4-bit layout to FastEPD's.
//
// Both hold two pixels per byte, 0 = black and 15 = white. LilyGo-EPD47 keeps
// the left pixel in the low nibble, FastEPD in the high nibble.
#pragma once

#include <stddef.h>
#include <stdint.h>

// `bytes` is width * height / 2. With `upsideDown` the image is turned 180 degrees.
// `src` and `dst` must not overlap.
void toFastEpd4bpp(const uint8_t *src, uint8_t *dst, size_t bytes, bool upsideDown);
