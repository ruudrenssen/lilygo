// When each data source is due, shared by both dashboards. The LilyGo asks once
// per 15-minute wake, the CrowPanel once a minute; the rules are the same:
// internet status every time, prices once per quarter, weather once per hour,
// the waste calendar once per local day (failures retried after 10 minutes).
#pragma once

#include <stdint.h>

#include "sleep_state.h"

namespace home {

constexpr int64_t kRetrySeconds = 10 * 60;        // after a failed fetch
constexpr int64_t kIncompleteRetrySeconds = 3600; // this year's calendar came, next year's didn't

struct Due {
    bool wan, prices, weather, waste;
};

// `today` is the local day (daysFromCivil). `refreshAll`: power-on or button.
Due dueAt(const SavedState &, int64_t nowUtc, int32_t today, bool refreshAll);

// Record a fetch: sets the next due time, and on success the freshness time.
// `complete` false: this year's calendar came, next year's didn't (retry later).
void markWaste(SavedState &, int64_t nowUtc, int32_t today, bool ok, bool complete);
void markWeather(SavedState &, int64_t nowUtc, bool ok); // ok: next whole hour; else +10 min
void markPrices(SavedState &, int64_t nowUtc, bool ok);  // next quarter, either way

} // namespace home
