#include "layout.h"

namespace ui {

using morse::Action;
using morse::Screen;
using morse::View;

namespace {

constexpr int kLeft = 40, kRight = 920, kHalf = 430;
constexpr int kBottomY = 456, kBottomH = 68;
constexpr Rect kKeyArea = {0, 100, 960, 340};

bool inside(const Rect &r, int x, int y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

} // namespace

Rect gridCell(int index) {
    return {33 + (index % kGridColumns) * 100, 112 + (index / kGridColumns) * 82, 94, 76};
}

int buttonsOf(const View &v, Button *out) {
    int n = 0;
    auto add = [&](int x, int y, int w, int h, Action a) { out[n++] = {{x, y, w, h}, a}; };
    switch (v.screen) {
    case Screen::Start:
        add(kLeft, 92, kHalf, 76, Action::BySound);
        add(kRight - kHalf, 92, kHalf, 76, Action::EasyFirst);
        add(kLeft, 344, kHalf, 92, Action::Listen);
        add(kRight - kHalf, 344, kHalf, 92, Action::Send);
        add(kRight - 200, kBottomY + 4, 200, 60, Action::Settings);
        break;
    case Screen::Intro:
        add(kLeft, kBottomY, 270, kBottomH, Action::Play);
        add(345, kBottomY, 270, kBottomH, Action::Next);
        add(kRight - 270, kBottomY, 270, kBottomH, Action::Stop);
        break;
    case Screen::Listen:
        add(kLeft, kBottomY, 270, kBottomH, Action::Play);
        if (v.verdict == morse::Verdict::Wrong) add(345, kBottomY, 270, kBottomH, Action::Next);
        add(kRight - 270, kBottomY, 270, kBottomH, Action::Stop);
        break;
    case Screen::Send:
        add(kRight - 270, kBottomY, 270, kBottomH, Action::Stop);
        break;
    case Screen::Result:
        add(kLeft, kBottomY, kHalf, kBottomH, v.mode == morse::Mode::Listen ? Action::Listen : Action::Send);
        add(kRight - kHalf, kBottomY, kHalf, kBottomH, Action::Back);
        break;
    case Screen::Settings:
        add(300, 120, 90, 76, Action::PitchDown);
        add(570, 120, 90, 76, Action::PitchUp);
        add(kRight - 230, 120, 230, 76, Action::TestBeep);
        add(kRight - 350, 230, 350, 76, Action::AddLetter);
        add(kRight - 350, 340, 350, 76, Action::StartOver);
        add(kLeft, kBottomY, 270, kBottomH, Action::Back);
        break;
    case Screen::ConfirmReset:
        add(kLeft, kBottomY, kHalf, kBottomH, Action::Back);
        add(kRight - kHalf, kBottomY, kHalf, kBottomH, Action::Confirm);
        break;
    }
    return n;
}

morse::Tap hit(const View &v, int x, int y) {
    morse::Tap tap;
    Button buttons[kMaxButtons];
    const int n = buttonsOf(v, buttons);
    for (int i = 0; i < n; i++)
        if (inside(buttons[i].at, x, y)) tap.action = buttons[i].action;
    if (v.screen == Screen::Listen)
        for (int i = 0; i < v.unlocked; i++)
            if (inside(gridCell(i), x, y)) {
                tap.action = Action::Answer;
                tap.index = i;
            }
    return tap;
}

bool inKeyArea(const View &v, int x, int y) { return v.screen == Screen::Send && inside(kKeyArea, x, y); }

} // namespace ui
