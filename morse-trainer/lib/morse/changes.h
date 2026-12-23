// Works out which pixels differ between two pictures, so that the panel only
// has to touch those: first turn what was dark white, then draw what's new.
#pragma once

#include <stdint.h>

namespace morse {

struct Changes {
    int top = 0, rows = 0; // rows with a change in them; 0 rows = nothing changed
    bool erase = false;    // some pixels must be made white first
    bool draw = false;     // some pixels get a new gray or black
};

// Pictures are `width` x `height` pixels of 4 bits, two per byte, 0 = black and
// 15 = white. Fills two more of the same size, in which white means "leave this
// pixel alone": `erase` is black where a dark pixel changed, and `draw` has the
// new value of every changed pixel.
Changes findChanges(const uint8_t *before, const uint8_t *after, int width, int height, uint8_t *erase,
                    uint8_t *draw);

} // namespace morse
