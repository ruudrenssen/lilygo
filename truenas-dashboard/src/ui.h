// Draws dashboard screens into a 960x540, 4-bit grayscale framebuffer.
// Only uses the LilyGo-EPD47 framebuffer drawing functions (no panel I/O), so
// it can also be compiled on a host to render previews (see tools/preview).
#pragma once

#include <stdint.h>

#include "nas_model.h"

namespace ui {

enum class View { Dashboard, Alerts };

struct Status {
    bool haveData = false;      // a snapshot has been fetched at least once
    bool lastFetchOk = false;
    char dataTime[16] = "";     // when the shown data was fetched, e.g. "14:32"
    char attemptTime[16] = "";  // when the last fetch was attempted
    char error[96] = "";        // reason the last fetch failed
    int rssi = 0;               // dBm, 0 = unknown
    float batteryVolts = 0;     // 0 = unknown / USB only
};

void renderDashboard(uint8_t *fb, const nas::Snapshot &s, const Status &st);
void renderAlerts(uint8_t *fb, const nas::Snapshot &s, const Status &st);
void renderMessage(uint8_t *fb, const char *title, const char *detail);

// Touch hit areas on the dashboard.
bool hitAlertsBox(int x, int y);

} // namespace ui
