#include <string.h>
#include <unity.h>

#include "changes.h"

using namespace morse;

constexpr int W = 16, H = 10, kBytes = W * H / 2;
static uint8_t before[kBytes], after[kBytes], erase[kBytes], draw[kBytes];

void setUp() {
    memset(before, 0xFF, kBytes);
    memset(after, 0xFF, kBytes);
}
void tearDown() {}

static void set(uint8_t *p, int x, int y, uint8_t v) {
    uint8_t &b = p[y * W / 2 + x / 2];
    b = (uint8_t)(x % 2 ? (b & 0x0F) | (v << 4) : (b & 0xF0) | v);
}
static int get(const uint8_t *p, int x, int y) {
    const uint8_t b = p[y * W / 2 + x / 2];
    return x % 2 ? b >> 4 : b & 0x0F;
}
static int touched(const uint8_t *p) {
    int n = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) n += get(p, x, y) != 15;
    return n;
}
static Changes run() { return findChanges(before, after, W, H, erase, draw); }

static void test_no_change() {
    set(before, 3, 3, 0);
    set(after, 3, 3, 0);
    const Changes c = run();
    TEST_ASSERT_EQUAL(0, c.rows);
    TEST_ASSERT_FALSE(c.erase || c.draw);
    TEST_ASSERT_EQUAL(0, touched(erase) + touched(draw)); // a black pixel that stays is left alone
}

static void test_white_to_black() {
    set(after, 5, 4, 0);
    const Changes c = run();
    TEST_ASSERT_EQUAL(4, c.top);
    TEST_ASSERT_EQUAL(1, c.rows);
    TEST_ASSERT_FALSE(c.erase);
    TEST_ASSERT_TRUE(c.draw);
    TEST_ASSERT_EQUAL(0, get(draw, 5, 4));
    TEST_ASSERT_EQUAL(1, touched(draw));
}

static void test_black_to_white() {
    set(before, 5, 4, 0);
    set(before, 4, 4, 0); // its neighbour in the same byte stays
    set(after, 4, 4, 0);
    const Changes c = run();
    TEST_ASSERT_TRUE(c.erase);
    TEST_ASSERT_FALSE(c.draw);
    TEST_ASSERT_EQUAL(0, get(erase, 5, 4));
    TEST_ASSERT_EQUAL(1, touched(erase));
}

static void test_gray_to_other_gray() {
    set(before, 0, 0, 6);
    set(after, 0, 0, 10);
    const Changes c = run();
    TEST_ASSERT_TRUE(c.erase && c.draw);
    TEST_ASSERT_EQUAL(0, get(erase, 0, 0)); // all the way to white
    TEST_ASSERT_EQUAL(10, get(draw, 0, 0));
}

static void test_rows_span_all_changes() {
    set(after, 0, 2, 0);
    set(before, 15, 9, 0);
    const Changes c = run();
    TEST_ASSERT_EQUAL(2, c.top);
    TEST_ASSERT_EQUAL(8, c.rows);
    TEST_ASSERT_EQUAL(1, touched(erase));
    TEST_ASSERT_EQUAL(1, touched(draw));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_no_change);
    RUN_TEST(test_white_to_black);
    RUN_TEST(test_black_to_white);
    RUN_TEST(test_gray_to_other_gray);
    RUN_TEST(test_rows_span_all_changes);
    return UNITY_END();
}
