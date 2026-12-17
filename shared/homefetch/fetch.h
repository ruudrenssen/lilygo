// Fetches the dashboard's four data sources into a SavedState. Shared by the
// LilyGo and CrowPanel dashboards; each passes its own settings in FetchConfig.
// Needs WiFi to be up. Logs one line per source to Serial, never the API key.
#pragma once

#include "home_model.h"
#include "sleep_state.h"

namespace home {

struct FetchConfig {
    const char *rd4Postcode;    // "6466 GW"
    const char *rd4HouseNumber; // "36"
    const char *rd4HouseExt;    // ""
    double lat, lon;            // weather location
    int iconHours;              // weather icon = most severe of this many hours ahead
    const char *unifiHost;      // UniFi gateway, e.g. "192.168.1.1"
    const char *unifiApiKey;
};

class Fetcher {
public:
    Fetcher(const FetchConfig &, SavedState &);

    // The agenda shown, rebuilt from the saved pickups after a deep sleep.
    void restoreAgenda();
    const Agenda &agenda() const { return *agenda_; }
    // Copies the pickups from `today` on into the saved state.
    void saveAgenda(Ymd today);

    // Each returns true when the source answered with usable data, which then
    // replaces the saved data. On failure the saved data stays.
    bool waste(Ymd today, bool &complete); // complete: next year's part came too (December)
    bool weather();
    bool prices(int64_t nowUtc);          // dynamisch-tarief.nl, gaps filled from EnergyZero
    bool wan(bool wifiUp);                // two failures in a row = router unreachable

private:
    bool energyZero(int64_t nowUtc, PriceSeries &ez);

    const FetchConfig &cfg_;
    SavedState &st_;
    // Two agendas so a failed or partial RD4 fetch never wipes the shown one.
    Agenda a_, b_;
    Agenda *agenda_ = &a_;
};

} // namespace home
