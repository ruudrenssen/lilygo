#include <unity.h>

#include "tick.h"

using namespace crow;

void setUp() {}
void tearDown() {}

// 17 Dec 2026 (UTC) h:m:s, and the matching local day*24+hour (CET = UTC+1).
static const int64_t kDay = 20804; // days since 1970 for 2026-12-17
static int64_t at(int h, int m, int s = 0) { return kDay * 86400 + h * 3600 + m * 60 + s; }
static int32_t localHour(int h) { return (int32_t)(kDay * 24 + h + 1); }

static void test_first_draw_full() {
    TickState t;
    TEST_ASSERT_EQUAL(Refresh::Full, refreshAt(t, at(12, 0, 5), localHour(12), true, false));
}

static void test_partial_each_minute() {
    TickState t;
    refreshAt(t, at(12, 0, 5), localHour(12), true, false);
    TEST_ASSERT_EQUAL(Refresh::None, refreshAt(t, at(12, 0, 40), localHour(12), true, false)); // same minute
    TEST_ASSERT_EQUAL(Refresh::Partial, refreshAt(t, at(12, 1), localHour(12), true, false));
    TEST_ASSERT_EQUAL(Refresh::Partial, refreshAt(t, at(12, 2), localHour(12), true, false));
}

static void test_full_refresh_once_per_hour() {
    TickState t;
    refreshAt(t, at(12, 30), localHour(12), true, false);
    TEST_ASSERT_EQUAL(Refresh::Partial, refreshAt(t, at(12, 59), localHour(12), true, false));
    TEST_ASSERT_EQUAL(Refresh::Full, refreshAt(t, at(13, 0), localHour(13), true, false));
    TEST_ASSERT_EQUAL(Refresh::Partial, refreshAt(t, at(13, 1), localHour(13), true, false));
}

static void test_button_full() {
    TickState t;
    refreshAt(t, at(12, 30), localHour(12), true, false);
    TEST_ASSERT_EQUAL(Refresh::Full, refreshAt(t, at(12, 30, 20), localHour(12), true, true));
    TEST_ASSERT_EQUAL(Refresh::Partial, refreshAt(t, at(12, 31), localHour(12), true, false));
}

static void test_clock_jump_back() {
    // Last Sunday of October: 03:00 CEST becomes 02:00 CET. The local hour goes
    // back; that hour already had its full refresh, so no second one.
    TickState t;
    refreshAt(t, at(0, 0), localHour(2), true, false);              // 02:00, full
    TEST_ASSERT_EQUAL(Refresh::Full, refreshAt(t, at(1, 0), localHour(3), true, false));
    TEST_ASSERT_EQUAL(Refresh::Partial, refreshAt(t, at(1, 1), localHour(2), true, false)); // back to 02:01
    TEST_ASSERT_EQUAL(Refresh::Partial, refreshAt(t, at(2, 0), localHour(3), true, false)); // 03:00 again
    TEST_ASSERT_EQUAL(Refresh::Full, refreshAt(t, at(3, 0), localHour(4), true, false));
}

static void test_tick_without_clock() {
    TickState t;
    TEST_ASSERT_EQUAL(Refresh::None, refreshAt(t, 5, 0, false, false));
    TEST_ASSERT_EQUAL(Refresh::None, refreshAt(t, 65, 0, false, true));
    // The first draw once the clock is set is still a full one.
    TEST_ASSERT_EQUAL(Refresh::Full, refreshAt(t, at(12, 0), localHour(12), true, false));
}

static void test_tick_wifi_down_still_redraws() {
    // WiFi is not an input: the screen keeps ticking with the last data.
    TickState t;
    refreshAt(t, at(12, 0), localHour(12), true, false);
    for (int m = 1; m < 10; m++) TEST_ASSERT_EQUAL(Refresh::Partial, refreshAt(t, at(12, m), localHour(12), true, false));
}

static void test_ms_to_next_minute() {
    TEST_ASSERT_EQUAL_UINT32(300, msToNextMinute(at(12, 0, 59) * 1000 + 900));
    TEST_ASSERT_EQUAL_UINT32(60200, msToNextMinute(at(12, 1) * 1000));
    TEST_ASSERT_EQUAL_UINT32(30200, msToNextMinute(at(12, 1, 30) * 1000));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_first_draw_full);
    RUN_TEST(test_partial_each_minute);
    RUN_TEST(test_full_refresh_once_per_hour);
    RUN_TEST(test_button_full);
    RUN_TEST(test_clock_jump_back);
    RUN_TEST(test_tick_without_clock);
    RUN_TEST(test_tick_wifi_down_still_redraws);
    RUN_TEST(test_ms_to_next_minute);
    return UNITY_END();
}
