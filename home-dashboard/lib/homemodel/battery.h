// Battery state from voltage readings, one per wake.
//
// The T5 board's charger (HX6610S) only reports charging/full on two LEDs and
// the ESP32 can't see whether USB is plugged in, so charging and full are
// guessed from how the battery voltage moves between wakes.
#pragma once

#include <stdint.h>

namespace home {

constexpr float kNoBatteryVolts = 1.0f;  // below this: no battery fitted
constexpr float kEmptyVolts = 3.30f;     // below this twice in a row: stop waking
constexpr float kEmptyConfirmVolts = 3.35f; // the previous reading must be below this too
constexpr float kFullVolts = 4.15f;      // at or above, and steady: full
constexpr float kRiseVolts = 0.015f;     // rise over two wakes (each one up) that means charging
constexpr float kSteadyVolts = 0.010f;   // drop still counted as steady (ADC noise)
constexpr int kLowPercent = 3;           // at or below: empty icon with "!"

// Last readings, newest at volts[0]. A plain aggregate: it is kept in RTC
// memory across deep sleep.
struct BatteryHistory {
    float volts[3];
    uint8_t count;
};

void pushReading(BatteryHistory &, float volts);

// 0-100 from a LiPo discharge table, clamped.
int batteryPercent(float volts);

enum class BatteryState : uint8_t { None, Level, Charging, Full, Low, Empty };

struct BatteryView {
    BatteryState state;
    int percent;
};

// `previous` is the state shown after the last wake.
BatteryView batteryView(const BatteryHistory &, BatteryState previous);

} // namespace home
