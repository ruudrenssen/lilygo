#include <unity.h>

#include <initializer_list>

#include "layout.h"

using namespace morse;

void setUp() {}
void tearDown() {}

static View viewOf(Screen s) {
    View v;
    v.screen = s;
    v.unlocked = 11;
    v.pitch = kStartPitch;
    return v;
}

static const Screen kAll[] = {Screen::Start,  Screen::Intro,    Screen::Listen,      Screen::Send,
                              Screen::Result, Screen::Settings, Screen::ConfirmReset};

static bool overlap(const ui::Rect &a, const ui::Rect &b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static bool onPanel(const ui::Rect &r) { return r.x >= 0 && r.y >= 0 && r.x + r.w <= 960 && r.y + r.h <= 540; }

// Every button answers to a tap in its middle, and none is off the panel or
// over another one.
static void test_buttons() {
    for (Screen s : kAll) {
        View v = viewOf(s);
        v.verdict = Verdict::Wrong; // the screens with the most buttons
        ui::Button b[ui::kMaxButtons];
        const int n = ui::buttonsOf(v, b);
        TEST_ASSERT_TRUE(n >= 1 && n <= ui::kMaxButtons);
        for (int i = 0; i < n; i++) {
            const Tap t = ui::hit(v, b[i].at.x + b[i].at.w / 2, b[i].at.y + b[i].at.h / 2);
            TEST_ASSERT_EQUAL((int)b[i].action, (int)t.action);
            TEST_ASSERT_TRUE(onPanel(b[i].at));
            for (int j = 0; j < i; j++) TEST_ASSERT_FALSE(overlap(b[i].at, b[j].at));
            if (s == Screen::Listen)
                for (const char *c = orderOf(v.method); *c; c++) TEST_ASSERT_FALSE(overlap(b[i].at, ui::keyOf(*c)));
        }
        TEST_ASSERT_EQUAL((int)Action::None, (int)ui::hit(v, 2, 2).action);
    }
}

// At the ends of the range there's nothing left to do.
static void test_gray_buttons() {
    View v = viewOf(Screen::Settings);
    v.pitch = kMaxPitch;
    v.unlocked = kLetters;
    ui::Button b[ui::kMaxButtons];
    const int n = ui::buttonsOf(v, b);
    for (int i = 0; i < n; i++) {
        const bool gray = b[i].action == Action::PitchUp || b[i].action == Action::AddLetter;
        TEST_ASSERT_EQUAL(!gray, b[i].enabled);
        TEST_ASSERT_EQUAL((int)(gray ? Action::None : b[i].action), (int)ui::hit(v, b[i].at.x + 9, b[i].at.y + 9).action);
    }
}

static void test_keyboard() {
    for (Method m : {Method::BySound, Method::EasyFirst}) {
        View v = viewOf(Screen::Listen);
        v.method = m;
        for (int i = 0; i < kLetters; i++) {
            const char letter = orderOf(m)[i];
            const ui::Rect r = ui::keyOf(letter);
            TEST_ASSERT_TRUE(r.w > 0 && onPanel(r));
            for (int j = 0; j < i; j++) TEST_ASSERT_FALSE(overlap(r, ui::keyOf(orderOf(m)[j])));
            v.verdict = Verdict::Right;
            const Tap t = ui::hit(v, r.x + r.w / 2, r.y + r.h / 2);
            TEST_ASSERT_EQUAL(i < v.unlocked, ui::keyEnabled(v, letter));
            TEST_ASSERT_EQUAL((int)(i < v.unlocked ? Action::Answer : Action::None), (int)t.action);
            if (i < v.unlocked) TEST_ASSERT_EQUAL(i, t.index);
            v.verdict = Verdict::Wrong; // waiting for Next
            TEST_ASSERT_EQUAL((int)Action::None, (int)ui::hit(v, r.x + r.w / 2, r.y + r.h / 2).action);
        }
    }
}

static void test_next_only_after_a_mistake() {
    View v = viewOf(Screen::Listen);
    TEST_ASSERT_EQUAL((int)Action::None, (int)ui::hit(v, 480, 146).action);
    v.verdict = Verdict::Wrong;
    TEST_ASSERT_EQUAL((int)Action::Next, (int)ui::hit(v, 480, 146).action);
}

// The whole Send screen is a Morse button, up to the edges; only Stop stays Stop.
static void test_key_area() {
    TEST_ASSERT_TRUE(ui::inKeyArea(viewOf(Screen::Send), 480, 270));
    for (int x : {0, 959})
        for (int y : {0, 539}) TEST_ASSERT_TRUE(ui::inKeyArea(viewOf(Screen::Send), x, y));
    ui::Button b[ui::kMaxButtons];
    const int n = ui::buttonsOf(viewOf(Screen::Send), b);
    for (int i = 0; i < n; i++) TEST_ASSERT_FALSE(ui::inKeyArea(viewOf(Screen::Send), b[i].at.x, b[i].at.y));
    for (Screen s : kAll)
        if (s != Screen::Send) TEST_ASSERT_FALSE(ui::inKeyArea(viewOf(s), 480, 270));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_buttons);
    RUN_TEST(test_gray_buttons);
    RUN_TEST(test_keyboard);
    RUN_TEST(test_key_area);
    RUN_TEST(test_next_only_after_a_mistake);
    return UNITY_END();
}
