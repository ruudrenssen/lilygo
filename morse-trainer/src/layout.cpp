#include "layout.h"

#include <string.h>

namespace ui {

using morse::Action;
using morse::Screen;
using morse::View;

namespace {

constexpr int kLeft = 40, kRight = 920, kHalf = 430;
constexpr int kBottomY = 456, kBottomH = 68;

bool inside(const Rect &r, int x, int y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

} // namespace

Rect keyOf(char letter) {
    static const char *const kRows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    constexpr int kPitchX = 94, kPitchY = 82, kGap = 6, kTop = 208;
    for (int row = 0; row < 4; row++) {
        const char *at = strchr(kRows[row], letter);
        if (!letter || !at) continue;
        const int left = (960 - (int)strlen(kRows[row]) * kPitchX + kGap) / 2;
        return {left + (int)(at - kRows[row]) * kPitchX, kTop + row * kPitchY, kPitchX - kGap, kPitchY - kGap};
    }
    return {0, 0, 0, 0};
}

bool keyEnabled(const View &v, char letter) {
    const char *order = morse::orderOf(v.method);
    const char *at = strchr(order, letter);
    return v.screen == Screen::Listen && v.verdict != morse::Verdict::Wrong && letter && at &&
           at - order < v.unlocked;
}

int buttonsOf(const View &v, Button *out) {
    int n = 0;
    auto add = [&](int x, int y, int w, int h, Action a, bool enabled = true) {
        out[n++] = {{x, y, w, h}, a, enabled};
    };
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
        // Above the keyboard.
        add(kLeft, 112, 270, kBottomH, Action::Play);
        add(345, 112, 270, kBottomH, Action::Next, v.verdict == morse::Verdict::Wrong);
        add(kRight - 270, 112, 270, kBottomH, Action::Stop);
        break;
    case Screen::Send:
        add(kRight - 270, kBottomY, 270, kBottomH, Action::Stop);
        break;
    case Screen::Result:
        add(kLeft, kBottomY, kHalf, kBottomH, v.mode == morse::Mode::Listen ? Action::Listen : Action::Send);
        add(kRight - kHalf, kBottomY, kHalf, kBottomH, Action::Back);
        break;
    case Screen::Settings:
        add(300, 120, 90, 76, Action::PitchDown, v.pitch > morse::kMinPitch);
        add(570, 120, 90, 76, Action::PitchUp, v.pitch < morse::kMaxPitch);
        add(kRight - 230, 120, 230, 76, Action::TestBeep);
        add(kRight - 350, 230, 350, 76, Action::AddLetter, v.unlocked < morse::kLetters);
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
        if (buttons[i].enabled && inside(buttons[i].at, x, y)) tap.action = buttons[i].action;
    const char *order = morse::orderOf(v.method);
    for (int i = 0; order[i]; i++)
        if (keyEnabled(v, order[i]) && inside(keyOf(order[i]), x, y)) {
            tap.action = Action::Answer;
            tap.index = i;
        }
    return tap;
}

Rect beatCircle(int which) { return {which ? 494 : 406, 416, 60, 60}; }

Rect beatInside(int which) {
    const Rect r = beatCircle(which);
    return {r.x + kBeatLine, r.y + kBeatLine, r.w - 2 * kBeatLine, r.h - 2 * kBeatLine};
}

bool inKeyArea(const View &v, int x, int y) {
    return v.screen == Screen::Send && hit(v, x, y).action == Action::None;
 }

} // namespace ui
