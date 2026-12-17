#include "battery.h"

namespace home {

namespace {

struct Point {
    float volts;
    int percent;
};

// LiPo resting voltage against charge, highest first.
constexpr Point kTable[] = {
    {4.20f, 100}, {4.15f, 95}, {4.11f, 90}, {4.08f, 85}, {4.02f, 80}, {3.98f, 75}, {3.95f, 70},
    {3.91f, 65},  {3.87f, 60}, {3.85f, 55}, {3.84f, 50}, {3.82f, 45}, {3.80f, 40}, {3.79f, 35},
    {3.77f, 30},  {3.75f, 25}, {3.73f, 20}, {3.71f, 15}, {3.69f, 10}, {3.61f, 5},  {3.30f, 0},
};
constexpr int kPoints = sizeof kTable / sizeof kTable[0];

} // namespace

void pushReading(BatteryHistory &h, float volts) {
    h.volts[2] = h.volts[1];
    h.volts[1] = h.volts[0];
    h.volts[0] = volts;
    if (h.count < 3) h.count++;
}

int batteryPercent(float v) {
    if (v >= kTable[0].volts) return 100;
    for (int i = 1; i < kPoints; i++) {
        if (v >= kTable[i].volts) {
            const Point &hi = kTable[i - 1], &lo = kTable[i];
            const float f = (v - lo.volts) / (hi.volts - lo.volts);
            return lo.percent + (int)(f * (hi.percent - lo.percent));
        }
    }
    return 0;
}

BatteryView batteryView(const BatteryHistory &h, BatteryState previous) {
    const float v0 = h.count ? h.volts[0] : 0;
    const int pct = batteryPercent(v0);
    if (v0 < kNoBatteryVolts) return {BatteryState::None, 0};
    if (v0 < kEmptyVolts) return {BatteryState::Empty, 0};
    if (h.count >= 2) {
        const float v1 = h.volts[1];
        const bool steady = v0 >= v1 - kSteadyVolts;
        if (v0 >= kFullVolts && steady) return {BatteryState::Full, 100};
        if (v0 - v1 >= kRiseVolts || (previous == BatteryState::Charging && steady))
            return {BatteryState::Charging, pct};
    }
    if (pct <= kLowPercent) return {BatteryState::Low, pct};
    return {BatteryState::Level, pct};
}

} // namespace home
