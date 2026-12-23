#include <unity.h>

#include "panel4bpp.h"

void setUp() {}
void tearDown() {}

// A 4x2 image with pixels 1..8, left pixel in the low nibble (LilyGo-EPD47).
static const uint8_t kSrc[4] = {0x21, 0x43, 0x65, 0x87};

static void test_same_way_up() {
    uint8_t dst[4];
    toFastEpd4bpp(kSrc, dst, sizeof dst, false);
    const uint8_t want[4] = {0x12, 0x34, 0x56, 0x78}; // left pixel in the high nibble
    TEST_ASSERT_EQUAL_HEX8_ARRAY(want, dst, 4);
}

static void test_upside_down() {
    uint8_t dst[4];
    toFastEpd4bpp(kSrc, dst, sizeof dst, true);
    const uint8_t want[4] = {0x87, 0x65, 0x43, 0x21}; // pixels 8..1
    TEST_ASSERT_EQUAL_HEX8_ARRAY(want, dst, 4);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_same_way_up);
    RUN_TEST(test_upside_down);
    return UNITY_END();
}
