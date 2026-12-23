// Where everything that can be tapped is, in panel pixels. No drawing here, so
// taps can be tested on the computer.
#pragma once

#include "trainer.h"

namespace ui {

struct Rect {
    int x, y, w, h;
};

struct Button {
    Rect at;
    morse::Action action;
    bool enabled; // false: shown in gray, and tapping it does nothing
};

constexpr int kMaxButtons = 6;

// The buttons on a screen; returns how many. The keyboard is separate.
int buttonsOf(const morse::View &, Button *out);

// Listen screen: the key of a letter or digit on the keyboard at the bottom.
Rect keyOf(char letter);

// Which keys can be tapped: the letters you have, while a question is open.
bool keyEnabled(const morse::View &, char letter);

// What a tap at (x, y) means.
morse::Tap hit(const morse::View &, int x, int y);

// Send screen: the metronome's two circles, 0 = left, 1 = right. The inside is
// what switches between black and white, within an outline that stays.
constexpr int kBeatLine = 3;
Rect beatCircle(int which);
Rect beatInside(int which);

// Send screen: everything except Stop works like the Morse button.
bool inKeyArea(const morse::View &, int x, int y);

} // namespace ui
