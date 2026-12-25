// Adds up how much battery the board uses asleep and awake, to find out what
// drains it. Only in the t5-pro-meter build: it needs the Pro's fuel gauge.
//
// The gauge (BQ27220) counts the charge taken out of the battery, also while the
// board sleeps. It is read at the start and at the end of every wake; what was
// used in between belongs to the wake, the rest to the sleep before it. Each step
// is rounded to whole mAh, so the totals only mean something after a few hours.
//
// A measurement starts at the first sleep without USB and stops when USB is seen;
// its totals stay readable until the next one starts.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace power {

// Kept in RTC memory across deep sleep: a plain aggregate, no constructors.
struct Meter {
    uint32_t magic, checksum;
    int64_t since;       // UTC, start of the current sleep or wake
    uint32_t sleepSec, awakeSec, longestSec;
    uint32_t sleepMah, awakeMah;
    uint32_t wakes;      // completed ones
    uint32_t wifiFails;  // wakes without WiFi
    uint32_t crashes;    // wakes that never got to sleep
    uint32_t lastCount;  // gauge reading at `since`
    uint32_t running;    // measuring now
    uint32_t awake;      // between onWake() and onSleep()
};

struct Reading {
    bool ok;        // the gauge and the charger answered
    bool usb;       // USB power present
    uint16_t count; // mAh taken out of the battery; goes down while charging
};

// Clears the meter unless it holds valid data. Call once per boot.
void restore(Meter &);
void onWake(Meter &, const Reading &, int64_t nowUtc);
void onSleep(Meter &, const Reading &, int64_t nowUtc, bool clockValid, uint32_t awakeMs, bool wifiOk);

// Short Dutch lines for the screen; unused ones are empty.
constexpr int kLines = 5;
struct Text {
    char line[kLines][32];
};
Text describe(const Meter &);

} // namespace power
