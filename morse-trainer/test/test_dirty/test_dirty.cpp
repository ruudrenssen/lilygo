#include <string.h>
#include <unity.h>

#include <initializer_list>

#include "dirty.h"

using namespace morse;

constexpr int W = 64, H = 100;
static uint8_t before[W * H / 2], after[W * H / 2];
static Band bands[3];

void setUp() {
    memset(before, 0xFF, sizeof before);
    memset(after, 0xFF, sizeof after);
}
void tearDown() {}

static void dot(int x, int y) { after[y * W / 2 + x / 2] &= x % 2 ? 0x0F : 0xF0; }
static int run() { return dirtyBands(before, after, W, H, bands, 3); }

static void check(const Band &b, int x, int y, int w, int h) {
    TEST_ASSERT_EQUAL(x, b.x);
    TEST_ASSERT_EQUAL(y, b.y);
    TEST_ASSERT_EQUAL(w, b.w);
    TEST_ASSERT_EQUAL(h, b.h);
}

static void test_no_change() { TEST_ASSERT_EQUAL(0, run()); }

static void test_one_pixel() {
    dot(33, 50);
    TEST_ASSERT_EQUAL(1, run());
    check(bands[0], 32, 50, 2, 1);
}

static void test_corners() {
    dot(0, 0);
    dot(63, 99);
    TEST_ASSERT_EQUAL(2, run());
    check(bands[0], 0, 0, 2, 1);
    check(bands[1], 62, 99, 2, 1);
}

static void test_close_changes_share_a_band() {
    dot(40, 10);
    dot(10, 20);
    TEST_ASSERT_EQUAL(1, run());
    check(bands[0], 10, 10, 32, 11);
}

static void test_too_many_bands_are_merged() {
    for (int y : {0, 20, 40, 60, 80}) dot(y / 2, y);
    TEST_ASSERT_EQUAL(3, run());
    check(bands[2], 20, 40, 22, 41);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_no_change);
    RUN_TEST(test_one_pixel);
    RUN_TEST(test_corners);
    RUN_TEST(test_close_changes_share_a_band);
    RUN_TEST(test_too_many_bands_are_merged);
    return UNITY_END();
}
