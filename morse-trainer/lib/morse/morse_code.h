// The Morse alphabet (letters and digits) and how it sounds.
#pragma once

#include <stdint.h>

namespace morse {

constexpr int kLetters = 36;

// "-.-" for 'K'. nullptr for anything but A-Z and 0-9.
const char *codeFor(char letter);

// 'K' for "-.-". 0 when no letter has that code.
char letterFor(const char *code);

// One dot, in milliseconds. A dash is 3 of these.
int unitMs(int wpm);

// Milliseconds of tone, silence, tone, ... starting and ending with a tone.
struct Pattern {
    uint16_t ms[9];
    uint8_t count;
};

// Empty (count 0) for an unknown letter.
Pattern patternFor(char letter, int wpm);

} // namespace morse
