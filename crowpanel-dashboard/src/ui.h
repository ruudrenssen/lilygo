// Draws the home dashboard for the CrowPanel 5.79" (792x272, black and white)
// on any Adafruit_GFX target: the GxEPD2 display on the board, a GFXcanvas1 on
// a computer for previews (tools/preview).
//
// Three columns: waste calendar | weather (big icon and temperature) with the
// date | electricity prices. Fonts are 1-bit and drawn at their own size only.
#pragma once

#include <Adafruit_GFX.h>
#include <stdint.h>

#include "home_model.h"

namespace crow {

constexpr int kWidth = 792, kHeight = 272;
// The first kDeadLeft columns (the panel end away from the ribbon cable, on the
// left with setRotation(2)) stopped updating on Rudy's panel (Dec 2026): nothing
// is drawn there.
constexpr int kDeadLeft = 40;
// Column edges: [kDeadLeft, kAgendaRight) | [kMiddleLeft, kMiddleRight) | [kPricesLeft, kWidth).
constexpr int kAgendaRight = 232, kMiddleLeft = 233, kMiddleRight = 544, kPricesLeft = 545;

struct ScreenData {
    home::Ymd today;
    int hour = 0, minute = 0;         // local time, "bijgewerkt: HH:MM"
    int32_t utcOffsetSec = 3600;      // local time = UTC + this
    const home::Agenda *agenda = nullptr;
    const home::Weather *weather = nullptr;
    const home::PriceSeries *prices = nullptr;
    int64_t nowUtc = 0;
    home::WanStatus wan;
    const char *place = "Kerkrade";
    const char *wan1Name = "Odido";
    const char *wan2Name = "KPN";
};

void renderHome(Adafruit_GFX &, const ScreenData &); // clears to white first
void renderMessage(Adafruit_GFX &, const char *title, const char *detail);

namespace detail { // one column each, for the preview's bounds check
void drawAgenda(Adafruit_GFX &, const ScreenData &);
void drawMiddle(Adafruit_GFX &, const ScreenData &);
void drawPrices(Adafruit_GFX &, const ScreenData &);
} // namespace detail

} // namespace crow
