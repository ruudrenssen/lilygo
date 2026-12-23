// Turns the up and down of the Morse button into letters.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace morse {

class KeyDecoder {
public:
    static constexpr int kMaxMarks = 7;       // longer than any letter; more than this is "?"
    static constexpr uint32_t kDebounceMs = 10;
    static constexpr uint32_t kMinLetterGapMs = 700;

    // Forgets everything and sets the speed the learner is tapping at.
    // A button that is still held down from before is ignored until released.
    void begin(int wpm);

    // Call every few milliseconds.
    void sample(bool pressed, uint32_t nowMs);

    bool down() const { return down_; }                    // debounced: sound the side tone
    bool busy() const { return down_ || (marks_ > 0); }    // in the middle of a letter

    // True once for every finished letter: its dots and dashes, or "?" when
    // there were too many of them.
    bool take(char *code, size_t len);

private:
    uint32_t dashMs_ = 240, gapMs_ = kMinLetterGapMs;
    bool raw_ = false, down_ = false, waitRelease_ = true, started_ = false;
    uint32_t rawSince_ = 0, changedAt_ = 0;
    int marks_ = 0;
    char code_[kMaxMarks + 1] = "";
    char done_[kMaxMarks + 1] = "";
};

} // namespace morse
