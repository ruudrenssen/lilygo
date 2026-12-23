// Finds which parts of the screen changed, so only those need refreshing.
#pragma once

#include <stdint.h>

namespace morse {

struct Band {
    int x, y, w, h; // x and w are even: two pixels share a byte
};

// Compares two pictures of `width` x `height` pixels, 4 bits each, two per byte.
// Changes less than kBandGap rows apart end up in one band. Returns how many
// bands there are, at most `max`; what doesn't fit is merged into the last.
constexpr int kBandGap = 12;
int dirtyBands(const uint8_t *before, const uint8_t *after, int width, int height, Band *out, int max);

} // namespace morse
