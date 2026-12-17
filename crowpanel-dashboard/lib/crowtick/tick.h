// When the CrowPanel redraws, and how. The board ticks once a minute: a
// partial refresh (no black flash) each new minute, a full refresh (short flash,
// clears ghosting) at the first draw, after the button, and once per local hour.
#pragma once

#include <stdint.h>

namespace crow {

enum class Refresh { None, Partial, Full };

struct TickState {
    int64_t lastDrawUtc = 0;
    int32_t lastFullLocalHour = -1; // local days*24+hour of the last full refresh, -1 = never
};

// `localDayHour`: local days since 1970 * 24 + hour. Without a valid clock
// nothing is scheduled (the caller shows its own messages). Updates `t`.
Refresh refreshAt(TickState &t, int64_t nowUtc, int32_t localDayHour, bool clockValid, bool button);

// Milliseconds until 200 ms after the next whole minute.
uint32_t msToNextMinute(int64_t nowUtcMs);

} // namespace crow
