// The e-paper panel. Remembers what it shows and refreshes only what changed.
#pragma once

#include <stdint.h>

namespace display {

// False when there's no memory for the pictures.
bool begin();

// Draw the next picture here, then call show().
uint8_t *canvas();

// `all`: refresh the whole panel, which removes the ghosts of older pictures.
void show(bool all);

// Volts at the battery; about 0 without one.
float readBatteryVolts();

// Panel and sockets off.
void off();

} // namespace display
