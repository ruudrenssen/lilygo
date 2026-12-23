#include "key_decoder.h"

#include <stdio.h>
#include <string.h>

#include "morse_code.h"

namespace morse {

void KeyDecoder::begin(int wpm) {
    *this = KeyDecoder();
    const uint32_t unit = (uint32_t)unitMs(wpm);
    dashMs_ = 2 * unit;
    if (5 * unit > gapMs_) gapMs_ = 5 * unit;
}

// Times are always compared as differences, so the clock may wrap around.
void KeyDecoder::sample(bool pressed, uint32_t now) {
    if (!started_ || pressed != raw_) {
        started_ = true;
        raw_ = pressed;
        rawSince_ = now;
    }
    const bool stable = now - rawSince_ >= kDebounceMs;
    if (waitRelease_) {
        if (!stable || raw_) return;
        waitRelease_ = false;
    }
    if (stable && raw_ != down_) {
        down_ = raw_;
        // Presses are timed from edge to edge, so debouncing doesn't shorten them.
        const uint32_t held = rawSince_ - changedAt_;
        changedAt_ = rawSince_;
        if (!down_) {
            if (marks_ < kMaxMarks) {
                code_[marks_] = held < dashMs_ ? '.' : '-';
                code_[marks_ + 1] = 0;
            }
            if (marks_ <= kMaxMarks) marks_++;
        }
    }
    if (!down_ && !raw_ && marks_ && now - changedAt_ >= gapMs_) {
        snprintf(done_, sizeof done_, "%s", marks_ > kMaxMarks ? "?" : code_);
        marks_ = 0;
        code_[0] = 0;
    }
}

bool KeyDecoder::take(char *code, size_t len) {
    if (!done_[0]) return false;
    snprintf(code, len, "%s", done_);
    done_[0] = 0;
    return true;
}

} // namespace morse
