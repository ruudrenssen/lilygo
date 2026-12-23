// The touch screen, as single taps.
#pragma once

namespace touch_input {

bool begin(); // false when the touch chip doesn't answer

// True once per tap, when the finger lands.
bool readTap(int &x, int &y);

// Forgets taps made while the screen was being redrawn.
void flush();

// Puts the touch chip to sleep, and keeps it there during deep sleep.
void sleep();

} // namespace touch_input
