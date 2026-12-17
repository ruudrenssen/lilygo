#include <unity.h>

#include "battery.h"

using namespace home;

void setUp() {}
void tearDown() {}

// Newest reading first, like BatteryHistory itself.
static BatteryHistory history(float v0, float v1 = -1, float v2 = -1) {
    BatteryHistory h{};
    if (v2 >= 0) pushReading(h, v2);
    if (v1 >= 0) pushReading(h, v1);
    pushReading(h, v0);
    return h;
}

static void test_percent_table() {
    TEST_ASSERT_EQUAL(100, batteryPercent(4.20f));
    TEST_ASSERT_EQUAL(100, batteryPercent(4.25f));
    TEST_ASSERT_EQUAL(50, batteryPercent(3.84f));
    TEST_ASSERT_EQUAL(0, batteryPercent(3.30f));
    TEST_ASSERT_EQUAL(0, batteryPercent(3.00f));
    const int p = batteryPercent(3.65f);
    TEST_ASSERT_TRUE(p == 7 || p == 8);
}

static void test_battery_none() {
    TEST_ASSERT_EQUAL((int)BatteryState::None, (int)batteryView(history(0.05f), BatteryState::Level).state);
}

static void test_battery_empty() {
    TEST_ASSERT_EQUAL((int)BatteryState::Empty, (int)batteryView(history(3.25f), BatteryState::Level).state);
}

static void test_battery_low() {
    BatteryView v = batteryView(history(3.45f, 3.46f), BatteryState::Level);
    TEST_ASSERT_EQUAL((int)BatteryState::Low, (int)v.state);
    TEST_ASSERT_TRUE(v.percent <= 3);
}

static void test_battery_level() {
    BatteryView v = batteryView(history(3.84f, 3.86f), BatteryState::Level);
    TEST_ASSERT_EQUAL((int)BatteryState::Level, (int)v.state);
    TEST_ASSERT_EQUAL(50, v.percent);
}

static void test_battery_charging() {
    TEST_ASSERT_EQUAL((int)BatteryState::Charging,
                      (int)batteryView(history(3.90f, 3.87f), BatteryState::Level).state);
    // A slow rise keeps it charging once it was.
    TEST_ASSERT_EQUAL((int)BatteryState::Charging,
                      (int)batteryView(history(3.905f, 3.90f), BatteryState::Charging).state);
}

static void test_battery_full() {
    BatteryView v = batteryView(history(4.19f, 4.20f), BatteryState::Charging);
    TEST_ASSERT_EQUAL((int)BatteryState::Full, (int)v.state);
    TEST_ASSERT_EQUAL(100, v.percent);
    // One reading is not enough to call it full.
    TEST_ASSERT_EQUAL((int)BatteryState::Level, (int)batteryView(history(4.19f), BatteryState::None).state);
}

static void test_battery_unplugged_after_charging() {
    TEST_ASSERT_EQUAL((int)BatteryState::Level,
                      (int)batteryView(history(3.95f, 4.00f), BatteryState::Charging).state);
}

static void test_battery_noise_does_not_flip() {
    TEST_ASSERT_EQUAL((int)BatteryState::Level,
                      (int)batteryView(history(3.851f, 3.86f), BatteryState::Level).state);
    TEST_ASSERT_EQUAL((int)BatteryState::Level,
                      (int)batteryView(history(3.86f, 3.851f), BatteryState::Level).state);
}

static void test_push_reading() {
    BatteryHistory h{};
    pushReading(h, 3.1f);
    pushReading(h, 3.2f);
    pushReading(h, 3.3f);
    pushReading(h, 3.4f);
    TEST_ASSERT_EQUAL(3, h.count);
    TEST_ASSERT_EQUAL_FLOAT(3.4f, h.volts[0]);
    TEST_ASSERT_EQUAL_FLOAT(3.3f, h.volts[1]);
    TEST_ASSERT_EQUAL_FLOAT(3.2f, h.volts[2]);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_percent_table);
    RUN_TEST(test_battery_none);
    RUN_TEST(test_battery_empty);
    RUN_TEST(test_battery_low);
    RUN_TEST(test_battery_level);
    RUN_TEST(test_battery_charging);
    RUN_TEST(test_battery_full);
    RUN_TEST(test_battery_unplugged_after_charging);
    RUN_TEST(test_battery_noise_does_not_flip);
    RUN_TEST(test_push_reading);
    return UNITY_END();
}
