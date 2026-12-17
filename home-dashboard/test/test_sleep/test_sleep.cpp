#include <string.h>
#include <unity.h>

#include "sleep_state.h"

using namespace home;

void setUp() {}
void tearDown() {}

static SavedState state;   // big: keep it off the stack
static SavedState copy;
static Agenda agenda;
static uint8_t buffer[sizeof(SavedState)];

static void addEvent(Agenda &a, Ymd day, const char *label) {
    Event &e = a.events[a.count++];
    e.day = day;
    strncpy(e.label, label, sizeof e.label - 1);
}

static void test_saved_state_round_trip() {
    resetSavedState(state);
    state.eventCount = 3;
    state.events[2].day = Ymd(2026, 12, 19);
    state.prices.count = 1;
    state.prices.points[0].price = 0.25f;
    state.wanFailures = 1;
    sealSavedState(state);

    memcpy(buffer, &state, sizeof state);
    memcpy(&copy, buffer, sizeof copy);
    TEST_ASSERT_TRUE(savedStateValid(copy));
    TEST_ASSERT_EQUAL(3, copy.eventCount);
    TEST_ASSERT_EQUAL(19, copy.events[2].day.d);
    TEST_ASSERT_EQUAL_FLOAT(0.25f, copy.prices.points[0].price);
    TEST_ASSERT_EQUAL(1, copy.wanFailures);
    TEST_ASSERT_TRUE(copy.wasteDue);
}

static void test_saved_state_rejects_garbage() {
    memset(buffer, 0xA5, sizeof buffer);
    memcpy(&copy, buffer, sizeof copy);
    TEST_ASSERT_FALSE(savedStateValid(copy));

    resetSavedState(state);
    state.prices.count = 2;
    sealSavedState(state);
    memcpy(&copy, &state, sizeof copy);
    reinterpret_cast<uint8_t *>(&copy.prices)[4] ^= 0x01;
    TEST_ASSERT_FALSE(savedStateValid(copy));

    memcpy(&copy, &state, sizeof copy);
    copy.version = 0;
    TEST_ASSERT_FALSE(savedStateValid(copy));
}

static void test_trim_agenda_skips_past_days() {
    agenda.clear();
    for (int d = 15; d <= 18; d++) addEvent(agenda, Ymd(2026, 12, d), "GFT");
    Event out[kSavedEvents];
    size_t n = trimAgenda(agenda, Ymd(2026, 12, 17), out, kSavedEvents);
    TEST_ASSERT_EQUAL(2, n);
    TEST_ASSERT_EQUAL(17, out[0].day.d);
    TEST_ASSERT_EQUAL(18, out[1].day.d);
}

static void test_trim_agenda_caps_count() {
    agenda.clear();
    for (int i = 0; i < 100; i++) addEvent(agenda, civilFromDays(daysFromCivil(Ymd(2026, 12, 18)) + i), "PMD");
    Event out[kSavedEvents];
    TEST_ASSERT_EQUAL(kSavedEvents, trimAgenda(agenda, Ymd(2026, 12, 17), out, kSavedEvents));
}

static void test_restore_agenda() {
    resetSavedState(state);
    state.eventCount = 2;
    state.events[0].day = Ymd(2026, 12, 17);
    state.events[1].day = Ymd(2026, 12, 20);
    restoreAgenda(state, agenda);
    TEST_ASSERT_EQUAL(2, agenda.count);
    TEST_ASSERT_EQUAL(20, agenda.events[1].day.d);
}

static int64_t at(int h, int m, int s) { return (int64_t)daysFromCivil(Ymd(2026, 12, 17)) * 86400 + h * 3600 + m * 60 + s; }

static void test_sleep_seconds() {
    TEST_ASSERT_EQUAL_INT64(900, sleepSeconds(at(10, 1, 0), true, 15));  // wake 10:16:00
    TEST_ASSERT_EQUAL_INT64(61, sleepSeconds(at(10, 14, 59), true, 15));
    TEST_ASSERT_EQUAL_INT64(60, sleepSeconds(at(10, 0, 30), true, 15));  // 30 s, raised to the minimum
}

static void test_sleep_seconds_without_clock() {
    TEST_ASSERT_EQUAL_INT64(900, sleepSeconds(0, false, 15));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_saved_state_round_trip);
    RUN_TEST(test_saved_state_rejects_garbage);
    RUN_TEST(test_trim_agenda_skips_past_days);
    RUN_TEST(test_trim_agenda_caps_count);
    RUN_TEST(test_restore_agenda);
    RUN_TEST(test_sleep_seconds);
    RUN_TEST(test_sleep_seconds_without_clock);
    return UNITY_END();
}
