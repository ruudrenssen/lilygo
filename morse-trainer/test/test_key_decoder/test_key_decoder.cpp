#include <string.h>
#include <unity.h>

#include "key_decoder.h"

using namespace morse;

static KeyDecoder key;
static uint32_t now;

void setUp() { now = 1000; }
void tearDown() {}

static void hold(bool pressed, uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 1) key.sample(pressed, now++);
}

static void start(int wpm) {
    key.begin(wpm);
    hold(false, 50);
}

static void expect(const char *code) {
    char got[8] = "";
    TEST_ASSERT_TRUE(key.take(got, sizeof got));
    TEST_ASSERT_EQUAL_STRING(code, got);
    TEST_ASSERT_FALSE(key.take(got, sizeof got)); // only once
}

static void tapK(int unit) {
    hold(true, 3 * unit);
    hold(false, unit);
    hold(true, unit);
    hold(false, unit);
    hold(true, 3 * unit);
}

static void test_k_at_10_wpm() {
    start(10);
    tapK(120);
    hold(false, 720);
    expect("-.-");
}

static void test_dot_or_dash() {
    start(10);
    hold(true, 239);
    hold(false, 720);
    expect(".");
    hold(true, 241);
    hold(false, 720);
    expect("-");
}

static void test_letter_ends_after_silence() {
    char got[8];
    start(10);
    hold(true, 100);
    hold(false, 690);
    TEST_ASSERT_FALSE(key.take(got, sizeof got));
    TEST_ASSERT_TRUE(key.busy());
    hold(false, 20);
    TEST_ASSERT_TRUE(key.take(got, sizeof got));
    TEST_ASSERT_FALSE(key.busy());

    start(5); // slower tapping, longer pauses
    hold(true, 240);
    hold(false, 1190);
    TEST_ASSERT_FALSE(key.take(got, sizeof got));
    hold(false, 20);
    TEST_ASSERT_TRUE(key.take(got, sizeof got));
}

static void test_bounces_are_ignored() {
    start(10);
    hold(true, 6);
    hold(false, 800);
    char got[8];
    TEST_ASSERT_FALSE(key.take(got, sizeof got));
    // A dash whose contact chatters at both ends is still one dash.
    hold(true, 3);
    hold(false, 2);
    hold(true, 360);
    hold(false, 4);
    hold(true, 3);
    hold(false, 720);
    expect("-");
}

static void test_clock_wraps_around() {
    now = 0xFFFFFFFFu - 500;
    start(10);
    tapK(120);
    hold(false, 720);
    expect("-.-");
}

static void test_too_many_marks() {
    start(10);
    for (int i = 0; i < 300; i++) {
        hold(true, 60);
        hold(false, 60);
    }
    hold(false, 720);
    expect("?");
    hold(true, 60); // and it recovers
    hold(false, 720);
    expect(".");
}

static void test_seven_marks_are_kept() {
    start(10);
    for (int i = 0; i < 7; i++) {
        hold(true, 60);
        hold(false, 60);
    }
    hold(false, 720);
    expect(".......");
}

static void test_held_button() {
    char got[8];
    start(10);
    hold(true, 60000);
    TEST_ASSERT_FALSE(key.take(got, sizeof got));
    TEST_ASSERT_TRUE(key.down());
    // Still held when the next question starts: ignored until released.
    key.begin(10);
    hold(true, 500);
    TEST_ASSERT_FALSE(key.down());
    hold(false, 800);
    TEST_ASSERT_FALSE(key.take(got, sizeof got));
    hold(true, 100);
    hold(false, 720);
    expect(".");
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_k_at_10_wpm);
    RUN_TEST(test_dot_or_dash);
    RUN_TEST(test_letter_ends_after_silence);
    RUN_TEST(test_bounces_are_ignored);
    RUN_TEST(test_clock_wraps_around);
    RUN_TEST(test_too_many_marks);
    RUN_TEST(test_seven_marks_are_kept);
    RUN_TEST(test_held_button);
    return UNITY_END();
}
