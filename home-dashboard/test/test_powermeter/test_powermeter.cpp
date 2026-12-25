#include <string.h>
#include <unity.h>

#include "powermeter.h"

using namespace power;

static Meter m;
static const int64_t T0 = 1766600000;

void setUp() {
    memset(&m, 0xA5, sizeof m); // RTC memory after power-on
    restore(m);
}
void tearDown() {}

static Reading battery(uint16_t count) { return {true, false, count}; }
static Reading usb(uint16_t count) { return {true, true, count}; }

static void test_splits_sleep_and_awake() {
    onWake(m, battery(100), T0);
    onSleep(m, battery(103), T0 + 20, true, 20000, true); // starts the measurement
    onWake(m, battery(110), T0 + 920);
    onSleep(m, battery(111), T0 + 940, true, 20000, true);
    onWake(m, battery(118), T0 + 1840);
    onSleep(m, battery(120), T0 + 1880, true, 40000, false);
    TEST_ASSERT_EQUAL(14, m.sleepMah);
    TEST_ASSERT_EQUAL(3, m.awakeMah);
    TEST_ASSERT_EQUAL(1800, m.sleepSec);
    TEST_ASSERT_EQUAL(60, m.awakeSec);
    TEST_ASSERT_EQUAL(40, m.longestSec);
    TEST_ASSERT_EQUAL(2, m.wakes);
    TEST_ASSERT_EQUAL(1, m.wifiFails);
    const Text t = describe(m);
    TEST_ASSERT_EQUAL_STRING("Meting: 0,5 uur", t.line[0]);
    TEST_ASSERT_EQUAL_STRING("slaap 14mAh 28,0mA", t.line[1]);
    TEST_ASSERT_EQUAL_STRING("2 updates 3 mAh", t.line[2]);
    TEST_ASSERT_EQUAL_STRING("gem. 30 s, max 40 s", t.line[3]);
    TEST_ASSERT_EQUAL_STRING("wifi weg 1, crash 0", t.line[4]);
}

static void test_usb_stops_but_keeps_totals() {
    onSleep(m, battery(10), T0, true, 20000, true);
    onWake(m, battery(12), T0 + 900);
    onSleep(m, battery(13), T0 + 920, true, 20000, true);
    onWake(m, usb(5), T0 + 1000);
    onSleep(m, usb(4), T0 + 1020, true, 20000, true);
    TEST_ASSERT_FALSE(m.running);
    TEST_ASSERT_EQUAL(2, m.sleepMah);
    onWake(m, battery(0), T0 + 5000);
    TEST_ASSERT_EQUAL(2, m.sleepMah);
    onSleep(m, battery(1), T0 + 5020, true, 20000, true); // unplugged: a new measurement
    TEST_ASSERT_TRUE(m.running);
    TEST_ASSERT_EQUAL(0, m.sleepMah);
}

static void test_charging_between_wakes_stops() {
    onSleep(m, battery(300), T0, true, 20000, true);
    onWake(m, battery(250), T0 + 900);
    TEST_ASSERT_FALSE(m.running);
    TEST_ASSERT_EQUAL(0, m.sleepMah);
}

static void test_gauge_failure_stops() {
    onSleep(m, battery(300), T0, true, 20000, true);
    onWake(m, {false, false, 0}, T0 + 900);
    TEST_ASSERT_FALSE(m.running);
}

static void test_crash_counts_as_awake() {
    onSleep(m, battery(10), T0, true, 20000, true);
    onWake(m, battery(11), T0 + 900);
    onWake(m, battery(14), T0 + 930); // rebooted without sleeping
    TEST_ASSERT_EQUAL(1, m.crashes);
    TEST_ASSERT_EQUAL(1, m.sleepMah);
    TEST_ASSERT_EQUAL(3, m.awakeMah);
    TEST_ASSERT_EQUAL(30, m.awakeSec);
}

static void test_waits_for_the_clock() {
    onSleep(m, battery(10), 30, false, 20000, false);
    TEST_ASSERT_FALSE(m.running);
}

static void test_survives_sleep_not_corruption() {
    onSleep(m, battery(10), T0, true, 20000, true);
    restore(m);
    TEST_ASSERT_TRUE(m.running);
    m.sleepMah ^= 1;
    restore(m);
    TEST_ASSERT_FALSE(m.running);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_splits_sleep_and_awake);
    RUN_TEST(test_usb_stops_but_keeps_totals);
    RUN_TEST(test_charging_between_wakes_stops);
    RUN_TEST(test_gauge_failure_stops);
    RUN_TEST(test_crash_counts_as_awake);
    RUN_TEST(test_waits_for_the_clock);
    RUN_TEST(test_survives_sleep_not_corruption);
    return UNITY_END();
}
