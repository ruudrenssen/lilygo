// The e-paper panel. Remembers what it shows and only touches the
// pixels that change, without flashing.
#pragma once

#include <stdint.h>

namespace display {

// False when there's no memory for the pictures.
bool begin();

// Draw the next picture here, then call show().
uint8_t *canvas();

// `all`: flash the whole panel, which removes the ghosts of older pictures.
// Always done for the first picture.
void show(bool all);

struct Bar {
    int x, y, w, h;
};

// Makes one bar black and another on the same rows white in about 30 ms, for
// the metronome. Less crisp than show(). The next show() draws them afresh.
void swapBars(const Bar &toBlack, const Bar &toWhite);

// Volts at the battery; about 0 without one.
float readBatteryVolts();

// Panel and sockets off.
void off();

} // namespace display
