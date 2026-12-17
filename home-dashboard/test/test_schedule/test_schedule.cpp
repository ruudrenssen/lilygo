#include <unity.h>

#include "schedule.h"
#include "sleep_state.h"

using namespace home;

void setUp() {}
void tearDown() {}

static SavedState st; // big: keep it off the stack

// 17 Dec 2026 in UTC, plus h:m:s.
static int64_t at(int h, int m, int s = 0) { return (int64_t)daysFromCivil(Ymd(2026, 12, 17)) * 86400 + h * 3600 + m * 60 + s; }
static const int32_t kToday = daysFromCivil(Ymd(2026, 12, 17));

static void fresh() {
    resetSavedState(st);
    // Everything fetched fine at 12:01.
    markWaste(st, at(12, 1), kToday, true, true);
    markWeather(st, at(12, 1), true);
    markPrices(st, at(12, 1), true);
}

static void test_due_everything_on_refresh_all() {
    fresh();
    Due d = dueAt(st, at(12, 2), kToday, true);
    TEST_ASSERT_TRUE(d.wan && d.prices && d.weather && d.waste);
}

static void test_due_cold_state() {
    resetSavedState(st);
    Due d = dueAt(st, at(12, 2), kToday, false);
    TEST_ASSERT_TRUE(d.wan && d.prices && d.weather && d.waste);
}

static void test_due_wan_always() {
    fresh();
    TEST_ASSERT_TRUE(dueAt(st, at(12, 2), kToday, false).wan);
}

static void test_due_prices_each_quarter() {
    fresh();
    TEST_ASSERT_FALSE(dueAt(st, at(12, 14, 59), kToday, false).prices);
    TEST_ASSERT_TRUE(dueAt(st, at(12, 15), kToday, false).prices);
    // The LilyGo wakes at 1 minute past: due every wake.
    TEST_ASSERT_TRUE(dueAt(st, at(12, 16), kToday, false).prices);
    markPrices(st, at(12, 16), true);
    TEST_ASSERT_FALSE(dueAt(st, at(12, 17), kToday, false).prices);
    TEST_ASSERT_TRUE(dueAt(st, at(12, 30), kToday, false).prices);
    // A failed fetch waits for the next quarter too (the API is asked 4x an hour at most).
    markPrices(st, at(12, 31), false);
    TEST_ASSERT_FALSE(dueAt(st, at(12, 40), kToday, false).prices);
    TEST_ASSERT_TRUE(dueAt(st, at(12, 45), kToday, false).prices);
    TEST_ASSERT_EQUAL_INT64(at(12, 16), st.fresh.lastOkUtc[(int)Source::Prices]);
}

static void test_due_weather_hourly() {
    resetSavedState(st);
    markWeather(st, at(12, 5), true);
    TEST_ASSERT_FALSE(dueAt(st, at(12, 59, 59), kToday, false).weather);
    TEST_ASSERT_TRUE(dueAt(st, at(13, 0), kToday, false).weather);
    markWeather(st, at(13, 0), false); // failure: retry after 10 minutes
    TEST_ASSERT_FALSE(dueAt(st, at(13, 9), kToday, false).weather);
    TEST_ASSERT_TRUE(dueAt(st, at(13, 10), kToday, false).weather);
    TEST_ASSERT_EQUAL_INT64(at(12, 5), st.fresh.lastOkUtc[(int)Source::Weather]);
}

static void test_due_waste_on_new_day() {
    resetSavedState(st);
    markWaste(st, at(23, 50), kToday, true, true);
    TEST_ASSERT_FALSE(dueAt(st, at(23, 59), kToday, false).waste);
    TEST_ASSERT_TRUE(dueAt(st, at(23, 59) + 120, kToday + 1, false).waste); // 00:01 next day
    markWaste(st, at(23, 59) + 120, kToday + 1, true, true);
    TEST_ASSERT_FALSE(dueAt(st, at(23, 59) + 3600, kToday + 1, false).waste);
}

static void test_due_waste_new_day_failure_waits() {
    resetSavedState(st);
    markWaste(st, at(10, 0), kToday, true, true);
    const int64_t t = at(10, 0) + 86400; // next day, 10:00
    TEST_ASSERT_TRUE(dueAt(st, t, kToday + 1, false).waste);
    markWaste(st, t, kToday + 1, false, false);
    TEST_ASSERT_FALSE(dueAt(st, t + 60, kToday + 1, false).waste); // not every minute
    TEST_ASSERT_TRUE(dueAt(st, t + 600, kToday + 1, false).waste);
}

static void test_due_waste_retry_after_partial() {
    resetSavedState(st);
    // Next year's part failed (often: not published yet, all of December). The
    // always-on CrowPanel would otherwise ask RD4 every 10 minutes for weeks.
    markWaste(st, at(9, 0), kToday, true, false);
    TEST_ASSERT_FALSE(dueAt(st, at(9, 10), kToday, false).waste);
    TEST_ASSERT_FALSE(dueAt(st, at(9, 59), kToday, false).waste);
    TEST_ASSERT_TRUE(dueAt(st, at(10, 0), kToday, false).waste);
    markWaste(st, at(10, 0), kToday, true, true);
    TEST_ASSERT_FALSE(dueAt(st, at(10, 30), kToday, false).waste);
    TEST_ASSERT_EQUAL_INT64(at(10, 0), st.fresh.lastOkUtc[(int)Source::Waste]);
}

static void test_saved_state_version_2() {
    resetSavedState(st);
    TEST_ASSERT_EQUAL_UINT32(2, kSavedVersion);
    TEST_ASSERT_EQUAL_INT64(0, st.nextPricesUtc);
    TEST_ASSERT_TRUE(savedStateValid(st));
    markPrices(st, at(12, 1), true);
    sealSavedState(st);
    TEST_ASSERT_TRUE(savedStateValid(st));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_due_everything_on_refresh_all);
    RUN_TEST(test_due_cold_state);
    RUN_TEST(test_due_wan_always);
    RUN_TEST(test_due_prices_each_quarter);
    RUN_TEST(test_due_weather_hourly);
    RUN_TEST(test_due_waste_on_new_day);
    RUN_TEST(test_due_waste_new_day_failure_waits);
    RUN_TEST(test_due_waste_retry_after_partial);
    RUN_TEST(test_saved_state_version_2);
    return UNITY_END();
}
