// Draws the trainer into a 960x540, 4-bit grayscale framebuffer. Only uses
// LilyGo-EPD47's framebuffer functions, so it also runs on a computer for the
// previews (see tools/preview).
#pragma once

#include <stdint.h>

#include "battery.h"
#include "trainer.h"

namespace ui {

struct Extras {
    home::BatteryView battery = {home::BatteryState::None, 0};
};

void render(uint8_t *fb, const morse::View &, const Extras &);
void renderAsleep(uint8_t *fb);
void renderMessage(uint8_t *fb, const char *title, const char *detail);

} // namespace ui
