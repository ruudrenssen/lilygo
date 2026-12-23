#include "changes.h"

#include <initializer_list>
#include <string.h>

namespace morse {

Changes findChanges(const uint8_t *before, const uint8_t *after, int width, int height, uint8_t *erase,
                    uint8_t *draw) {
    const int stride = width / 2;
    memset(erase, 0xFF, (size_t)(stride * height));
    memset(draw, 0xFF, (size_t)(stride * height));
    Changes c;
    for (int y = 0; y < height; y++) {
        const int row = y * stride;
        if (!memcmp(before + row, after + row, (size_t)stride)) continue;
        if (!c.rows) c.top = y;
        c.rows = y + 1 - c.top;
        for (int i = row; i < row + stride; i++) {
            const uint8_t was = before[i], is = after[i];
            for (const uint8_t pixel : {(uint8_t)0x0F, (uint8_t)0xF0}) {
                if (!((was ^ is) & pixel)) continue;
                if ((was & pixel) != pixel) {
                    erase[i] &= (uint8_t)~pixel;
                    c.erase = true;
                }
                if ((is & pixel) != pixel) {
                    draw[i] &= (uint8_t)(is | ~pixel);
                    c.draw = true;
                }
            }
        }
    }
    return c;
}

} // namespace morse
