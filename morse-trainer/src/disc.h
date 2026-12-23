// Shape of a filled circle, shared by the drawing code and the metronome, which
// has to hit exactly the same pixels.
#pragma once

// How far in from the left and right edge row `row` of a circle starts, for a
// circle `size` pixels across.
inline int discInset(int size, int row) {
    const int d = 2 * row + 1 - size; // twice the distance to the middle
    int inset = 0;
    while ((size - 2 * inset) * (size - 2 * inset) + d * d > size * size) inset++;
    return inset;
}
