#include "sleep_state.h"

#include <string.h>

namespace home {

namespace {

// FNV-1a over everything after the checksum field.
uint32_t checksumOf(const SavedState &s) {
    const uint8_t *p = reinterpret_cast<const uint8_t *>(&s) + offsetof(SavedState, checksum) + sizeof s.checksum;
    const uint8_t *end = reinterpret_cast<const uint8_t *>(&s) + sizeof s;
    uint32_t h = 2166136261u;
    for (; p < end; p++) h = (h ^ *p) * 16777619u;
    return h;
}

} // namespace

void resetSavedState(SavedState &s) {
    memset(static_cast<void *>(&s), 0, sizeof s); // padding too, so the checksum is stable
    for (Event &e : s.events) e = Event();
    s.prices = PriceSeries();
    s.costs = PriceCosts();
    s.weather = Weather();
    s.wan = WanStatus();
    s.fresh = Freshness();
    s.wasteDue = true;
    s.shownBattery = BatteryState::None;
    sealSavedState(s);
}

void sealSavedState(SavedState &s) {
    s.magic = kSavedMagic;
    s.version = kSavedVersion;
    s.checksum = checksumOf(s);
}

bool savedStateValid(const SavedState &s) {
    return s.magic == kSavedMagic && s.version == kSavedVersion && s.checksum == checksumOf(s) &&
           s.eventCount <= kSavedEvents && s.prices.count <= kMaxPrices;
}

size_t trimAgenda(const Agenda &a, Ymd today, Event *out, size_t max) {
    const int32_t from = daysFromCivil(today);
    size_t n = 0;
    for (size_t i = 0; i < a.count && n < max; i++)
        if (daysFromCivil(a.events[i].day) >= from) out[n++] = a.events[i];
    return n;
}

void restoreAgenda(const SavedState &s, Agenda &a) {
    a.clear();
    for (size_t i = 0; i < s.eventCount && i < kSavedEvents; i++) a.events[a.count++] = s.events[i];
}

int64_t sleepSeconds(int64_t nowUtc, bool clockValid, int refreshMinutes) {
    const int64_t period = (int64_t)refreshMinutes * 60;
    if (!clockValid) return period;
    const int64_t wake = ((nowUtc - 60) / period + 1) * period + 60;
    const int64_t s = wake - nowUtc;
    return s < 60 ? 60 : s;
}

} // namespace home
