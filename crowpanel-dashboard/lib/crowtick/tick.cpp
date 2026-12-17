#include "tick.h"

namespace crow {

Refresh refreshAt(TickState &t, int64_t nowUtc, int32_t localDayHour, bool clockValid, bool button) {
    if (!clockValid) return Refresh::None;
    Refresh r = Refresh::None;
    // A local hour that goes back (end of summer time) already had its full refresh.
    if (button || t.lastFullLocalHour < 0 || localDayHour > t.lastFullLocalHour) {
        r = Refresh::Full;
        if (localDayHour > t.lastFullLocalHour) t.lastFullLocalHour = localDayHour;
    } else if (nowUtc / 60 != t.lastDrawUtc / 60) {
        r = Refresh::Partial;
    }
    if (r != Refresh::None) t.lastDrawUtc = nowUtc;
    return r;
}

uint32_t msToNextMinute(int64_t nowUtcMs) {
    const int64_t intoMinute = ((nowUtcMs % 60000) + 60000) % 60000;
    return (uint32_t)(60000 - intoMinute + 200);
}

} // namespace crow
