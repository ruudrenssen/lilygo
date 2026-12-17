#include "schedule.h"

namespace home {

namespace {
int64_t nextBoundary(int64_t utc, int64_t step) { return utc - ((utc % step) + step) % step + step; }
} // namespace

Due dueAt(const SavedState &st, int64_t nowUtc, int32_t today, bool refreshAll) {
    Due d;
    d.wan = true;
    d.prices = refreshAll || nowUtc >= st.nextPricesUtc;
    d.weather = refreshAll || nowUtc >= st.nextWeatherUtc;
    const bool newDay = st.fresh.lastOkUtc[(int)Source::Waste] != 0 && st.wasteDay != today;
    d.waste = refreshAll || ((st.wasteDue || newDay) && nowUtc >= st.nextWasteUtc);
    return d;
}

void markWaste(SavedState &st, int64_t nowUtc, int32_t today, bool ok, bool complete) {
    if (ok) {
        st.fresh.lastOkUtc[(int)Source::Waste] = nowUtc;
        st.wasteDay = today;
    }
    st.wasteDue = !(ok && complete);
    st.nextWasteUtc = nowUtc + (ok && !complete ? kIncompleteRetrySeconds : kRetrySeconds);
}

void markWeather(SavedState &st, int64_t nowUtc, bool ok) {
    if (ok) st.fresh.lastOkUtc[(int)Source::Weather] = nowUtc;
    // Whole hours are the same in UTC and in Dutch local time.
    st.nextWeatherUtc = ok ? nextBoundary(nowUtc, 3600) : nowUtc + kRetrySeconds;
}

void markPrices(SavedState &st, int64_t nowUtc, bool ok) {
    if (ok) st.fresh.lastOkUtc[(int)Source::Prices] = nowUtc;
    st.nextPricesUtc = nextBoundary(nowUtc, 900);
}

} // namespace home
