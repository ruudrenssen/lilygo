// Draws the home dashboard into a 960x540, 4-bit grayscale framebuffer.
// Only uses the LilyGo-EPD47 framebuffer drawing functions (no panel I/O), so
// it can also be compiled on a host to render previews (see tools/preview).
#pragma once

#include <stdint.h>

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
};

void renderHome(uint8_t *fb, const ScreenData &);

// Parts of the home screen that can be pushed to the panel on their own.
// Boxes may overlap; x and width are even (the framebuffer packs 2 px a byte).
enum Region : uint8_t {
    kRegionAgenda = 1 << 0,
    kRegionBadge = 1 << 1,
    kRegionDate = 1 << 2,
    kRegionWeather = 1 << 3,
    kRegionPrices = 1 << 4,
    kRegionFooter = 1 << 5,
};
constexpr uint8_t kRegionCount = 6;
struct Box {
    int x, y, w, h;
};
Box regionBox(Region);
void renderMessage(uint8_t *fb, const char *title, const char *detail);

} // namespace ui
