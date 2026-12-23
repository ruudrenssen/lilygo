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
    TEST_ASSERT_EQUAL((int)BatteryState::Empty, (int)batteryView(history(3.25f, 3.30f), BatteryState::Low).state);
}

// One low reading (a sag, or a charger without a battery) is not enough to stop waking.
static void test_battery_empty_needs_two_low_readings() {
    TEST_ASSERT_EQUAL((int)BatteryState::Low, (int)batteryView(history(3.25f), BatteryState::None).state);
    TEST_ASSERT_EQUAL((int)BatteryState::Low, (int)batteryView(history(3.25f, 3.60f), BatteryState::Level).state);
    TEST_ASSERT_EQUAL((int)BatteryState::Low, (int)batteryView(history(3.25f, 0.05f), BatteryState::None).state);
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
    // Two rises in a row.
    TEST_ASSERT_EQUAL((int)BatteryState::Charging,
                      (int)batteryView(history(3.90f, 3.87f, 3.84f), BatteryState::Level).state);
    // One rise is not enough.
    TEST_ASSERT_EQUAL((int)BatteryState::Level,
                      (int)batteryView(history(3.90f, 3.87f), BatteryState::Level).state);
    // A slow rise keeps it charging once it was.
    TEST_ASSERT_EQUAL((int)BatteryState::Charging,
                      (int)batteryView(history(3.905f, 3.90f, 3.895f), BatteryState::Charging).state);
}

// A single upward wobble on battery must not start "charging".
static void test_battery_wobble_does_not_start_charging() {
    TEST_ASSERT_EQUAL((int)BatteryState::Level,
                      (int)batteryView(history(3.87f, 3.85f, 3.858f), BatteryState::Level).state);
}

// Once charging, a flat or falling voltage over two wakes ends it (back on battery).
static void test_battery_charging_latch_releases() {
    TEST_ASSERT_EQUAL((int)BatteryState::Level,
                      (int)batteryView(history(3.851f, 3.86f, 3.852f), BatteryState::Charging).state);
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

// BQ25896 status register: bit 2 = USB power good, bits 3-4 = charge state.
static void test_bq25896_status() {
    TEST_ASSERT_EQUAL((int)Charge::NoUsb, (int)bq25896Charge(0x00));
    TEST_ASSERT_EQUAL((int)Charge::UsbIdle, (int)bq25896Charge(0x04));
    TEST_ASSERT_EQUAL((int)Charge::Charging, (int)bq25896Charge(0x0C));
    TEST_ASSERT_EQUAL((int)Charge::Charging, (int)bq25896Charge(0x34)); // fast charge from a USB port
    TEST_ASSERT_EQUAL((int)Charge::Done, (int)bq25896Charge(0x1C));
}

static void test_charger_view() {
    TEST_ASSERT_EQUAL((int)BatteryState::None, (int)batteryView(history(0.0f), Charge::UsbIdle).state);
    // Known from the first reading, no rise needed.
    BatteryView v = batteryView(history(3.84f), Charge::Charging);
    TEST_ASSERT_EQUAL((int)BatteryState::Charging, (int)v.state);
    TEST_ASSERT_EQUAL(50, v.percent);
    v = batteryView(history(4.12f), Charge::Done);
    TEST_ASSERT_EQUAL((int)BatteryState::Full, (int)v.state);
    TEST_ASSERT_EQUAL(100, v.percent);
    // Rising or high voltage alone is not charging or full here.
    TEST_ASSERT_EQUAL((int)BatteryState::Level, (int)batteryView(history(3.90f, 3.87f, 3.84f), Charge::NoUsb).state);
    TEST_ASSERT_EQUAL((int)BatteryState::Level, (int)batteryView(history(4.18f, 4.18f), Charge::NoUsb).state);
}

static void test_charger_view_empty() {
    TEST_ASSERT_EQUAL((int)BatteryState::Low, (int)batteryView(history(3.25f), Charge::NoUsb).state);
    TEST_ASSERT_EQUAL((int)BatteryState::Empty, (int)batteryView(history(3.25f, 3.30f), Charge::NoUsb).state);
    TEST_ASSERT_EQUAL((int)BatteryState::Low, (int)batteryView(history(3.25f, 3.30f), Charge::UsbIdle).state);
    TEST_ASSERT_EQUAL((int)BatteryState::Charging, (int)batteryView(history(3.25f, 3.30f), Charge::Charging).state);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_percent_table);
    RUN_TEST(test_battery_none);
    RUN_TEST(test_battery_empty);
    RUN_TEST(test_battery_empty_needs_two_low_readings);
    RUN_TEST(test_battery_wobble_does_not_start_charging);
    RUN_TEST(test_battery_charging_latch_releases);
    RUN_TEST(test_battery_low);
    RUN_TEST(test_battery_level);
    RUN_TEST(test_battery_charging);
    RUN_TEST(test_battery_full);
    RUN_TEST(test_battery_unplugged_after_charging);
    RUN_TEST(test_battery_noise_does_not_flip);
    RUN_TEST(test_push_reading);
    RUN_TEST(test_bq25896_status);
    RUN_TEST(test_charger_view);
    RUN_TEST(test_charger_view_empty);
    return UNITY_END();
}
