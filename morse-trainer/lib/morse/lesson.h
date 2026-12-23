// What to teach next: letter order, speeds, progress, and picking questions.
#pragma once

#include <stdint.h>

#include "morse_code.h"

namespace morse {

enum class Method : uint8_t { BySound, EasyFirst };
enum class Mode : uint8_t { Listen, Send };

constexpr int kMethods = 2, kModes = 2;
constexpr int kFirstLetters = 2;      // both methods start with two letters
constexpr int kSessionQuestions = 20;
constexpr int kPassScore = 18;        // this many right in Listen adds a letter
constexpr int kMinPitch = 400, kMaxPitch = 1000, kStartPitch = 600, kPitchStep = 50; // Hz

// The 36 letters in the order a method teaches them.
const char *orderOf(Method);

// Speed of the letters you hear, and of your own tapping, in words a minute.
int listenWpm(Method, int unlocked);
int sendWpm(Method, int unlocked);

struct MethodProgress {
    uint8_t unlocked;                  // letters you have, in orderOf()
    uint8_t introduced;                // letters that had their own screen already
    uint16_t misses[kModes][kLetters]; // last 10 answers, one bit each, 1 = wrong
};

// Saved as it is in memory, so a change here needs a new kProgressVersion.
struct Progress {
    uint16_t version;
    uint16_t pitch;
    Method method;
    MethodProgress methods[kMethods];
};
constexpr uint16_t kProgressVersion = 1;

Progress freshProgress();
MethodProgress freshMethod();
bool validProgress(const Progress &);

void recordAnswer(MethodProgress &, Mode, int index, bool right);

// How often a letter comes up compared to the others.
int letterWeight(const MethodProgress &, Mode, int index);

// A random number from 0 up to but not including `below`.
using Random = uint32_t (*)(uint32_t below);

// `last` and `beforeLast` are the previous two picks, or -1.
int pickLetter(const MethodProgress &, Mode, int last, int beforeLast, Random);

// Easy first: a short word made of unlocked letters, never `last`. nullptr
// while there are fewer than 3 such words.
const char *pickWord(const MethodProgress &, const char *last, Random);

} // namespace morse
