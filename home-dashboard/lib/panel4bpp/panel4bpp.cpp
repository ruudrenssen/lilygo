#include "panel4bpp.h"

void toFastEpd4bpp(const uint8_t *src, uint8_t *dst, size_t bytes, bool upsideDown) {
    if (upsideDown) {
        // Reversing the bytes reverses the byte order only; the opposite nibble
        // order of the two libraries takes care of the pixels within each byte.
        for (size_t i = 0; i < bytes; i++) dst[bytes - 1 - i] = src[i];
    } else {
        for (size_t i = 0; i < bytes; i++) dst[i] = (uint8_t)(src[i] << 4 | src[i] >> 4);
    }
}
