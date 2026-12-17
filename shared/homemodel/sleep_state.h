// What the dashboard keeps across deep sleep, and when it wakes next.
//
// Deep sleep wipes RAM and PSRAM; only RTC memory (8 KB) survives. The firmware
// keeps a SavedState as raw bytes in RTC_NOINIT memory and copies it in and out
// with memcpy: the structs here have default member initialisers, so a global
// SavedState in RTC_DATA_ATTR would be re-constructed (wiped) on every boot.
// RTC_NOINIT memory holds random bytes after power-on, hence the checksum.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "battery.h"
#include "home_model.h"

namespace home {

constexpr size_t kSavedEvents = 40;          // upcoming pickups kept across sleep
constexpr uint32_t kSavedMagic = 0x48444231; // "HDB1"
constexpr uint32_t kSavedVersion = 2;        // bump when SavedState changes

struct SavedState {
    uint32_t magic, version, checksum;
    Event events[kSavedEvents];
    uint16_t eventCount;
    PriceSeries prices;
    PriceCosts costs;
    Weather weather;
    WanStatus wan;
    uint8_t wanFailures;
    Freshness fresh;
    int64_t nextWasteUtc, nextWeatherUtc, nextPricesUtc;
    int32_t wasteDay; // local day (daysFromCivil) of the last good waste fetch
    bool wasteDue;
    BatteryHistory battery;
    BatteryState shownBattery;
};

static_assert(sizeof(SavedState) <= 6 * 1024, "SavedState must fit in RTC memory");

// Fresh defaults (nothing known, waste calendar due), sealed.
void resetSavedState(SavedState &);
// Sets magic, version and checksum. Call after the last change, before copying out.
void sealSavedState(SavedState &);
bool savedStateValid(const SavedState &);

// Copies the events on or after `today`, in order, at most `max`. Returns the count.
size_t trimAgenda(const Agenda &, Ymd today, Event *out, size_t max);
void restoreAgenda(const SavedState &, Agenda &);

// Seconds to sleep: until one minute past the next refresh boundary (prices
// change on the quarter), at least 60. Without a valid clock: refreshMinutes.
int64_t sleepSeconds(int64_t nowUtc, bool clockValid, int refreshMinutes);

} // namespace home
