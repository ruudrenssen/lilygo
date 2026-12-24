// Draws the home dashboard into a 960x540, 4-bit grayscale framebuffer.
// Only uses the LilyGo-EPD47 framebuffer drawing functions (no panel I/O), so
// it can also be compiled on a host to render previews (see tools/preview).
#pragma once

#include <stdint.h>

#include "battery.h"
#include "home_model.h"

namespace ui {

struct ScreenData {
    home::Ymd today;
    int hour = 0;
    int32_t utcOffsetSec = 3600;      // local time = UTC + this
    char updated[8] = "";             // "20:45", when the screen was drawn
    const home::Agenda *agenda = nullptr;
    const home::Weather *weather = nullptr;
    const home::PriceSeries *prices = nullptr;
    int64_t nowUtc = 0;
    home::WanStatus wan;
    home::Freshness fresh;
    bool wifiOk = true;
    const char *place = "Kerkrade";
    const char *wan1Name = "Odido";
    const char *wan2Name = "KPN";
    home::BatteryView battery = {home::BatteryState::None, 0}; // icon top right
};

void renderHome(uint8_t *fb, const ScreenData &);

// Small lines in place of the last agenda row: the battery measurement.
void drawNotes(uint8_t *fb, const char (*lines)[32], int count);

void renderMessage(uint8_t *fb, const char *title, const char *detail);

} // namespace ui
