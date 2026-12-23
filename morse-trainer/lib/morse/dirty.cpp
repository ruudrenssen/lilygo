#include "dirty.h"

#include <string.h>

namespace morse {

int dirtyBands(const uint8_t *before, const uint8_t *after, int width, int height, Band *out, int max) {
    const int stride = width / 2;
    int n = 0;
    for (int y = 0; y < height; y++) {
        const uint8_t *a = before + y * stride, *b = after + y * stride;
        if (!memcmp(a, b, (size_t)stride)) continue;
        int first = 0, last = stride - 1;
        while (a[first] == b[first]) first++;
        while (a[last] == b[last]) last--;
        const int left = first * 2, right = last * 2 + 2;
        Band *band = n ? &out[n - 1] : nullptr;
        if (band && (y - (band->y + band->h) < kBandGap || n == max)) {
            const int r = band->x + band->w > right ? band->x + band->w : right;
            if (left < band->x) band->x = left;
            band->w = r - band->x;
            band->h = y + 1 - band->y;
        } else {
            out[n++] = {left, y, right - left, 1};
        }
    }
    return n;
}

} // namespace morse
