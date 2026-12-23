#include "morse_code.h"

#include <string.h>

namespace morse {

namespace {

const char *const kAlpha[26] = {".-",   "-...", "-.-.", "-..",  ".",   "..-.", "--.",  "....", "..",
                                ".---", "-.-",  ".-..", "--",   "-.",  "---",  ".--.", "--.-", ".-.",
                                "...",  "-",    "..-",  "...-", ".--", "-..-", "-.--", "--.."};
const char *const kDigit[10] = {"-----", ".----", "..---", "...--", "....-",
                                ".....", "-....", "--...", "---..", "----."};

} // namespace

const char *codeFor(char letter) {
    if (letter >= 'A' && letter <= 'Z') return kAlpha[letter - 'A'];
    if (letter >= '0' && letter <= '9') return kDigit[letter - '0'];
    return nullptr;
}

char letterFor(const char *code) {
    for (int i = 0; i < 26; i++)
        if (!strcmp(kAlpha[i], code)) return (char)('A' + i);
    for (int i = 0; i < 10; i++)
        if (!strcmp(kDigit[i], code)) return (char)('0' + i);
    return 0;
}

int unitMs(int wpm) { return 1200 / wpm; }

Pattern patternFor(char letter, int wpm) {
    Pattern p = {};
    const char *code = codeFor(letter);
    if (!code) return p;
    const int unit = unitMs(wpm);
    for (const char *c = code; *c; c++) {
        if (p.count) p.ms[p.count++] = (uint16_t)unit;
        p.ms[p.count++] = (uint16_t)(*c == '-' ? 3 * unit : unit);
    }
    return p;
}

} // namespace morse
