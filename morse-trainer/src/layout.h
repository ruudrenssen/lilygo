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
};

constexpr int kMaxButtons = 6;

// The buttons on a screen; returns how many. The letter grid is separate.
int buttonsOf(const morse::View &, Button *out);

// Listen screen: the cell of the letter at place `index` in the method's order.
constexpr int kGridColumns = 9;
Rect gridCell(int index);

// What a tap at (x, y) means.
morse::Tap hit(const morse::View &, int x, int y);

// Send screen: everything except Stop works like the Morse button.
bool inKeyArea(const morse::View &, int x, int y);

} // namespace ui
