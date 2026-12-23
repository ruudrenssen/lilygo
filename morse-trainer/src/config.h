// Settings and wiring.
#pragma once

#include <stdint.h>

// The yellow wires. Socket P4 also carries IO45: never put the button there, the
// chip reads that pin while it starts.
constexpr int kBuzzerPin = 48; // socket P4, pin 2
constexpr int kKeyPin = 16;    // socket P5, pin 3, shared with the SD card: keep the slot empty.
                               // Not pin 2 (IO15): the board itself pulls that one high.

constexpr uint32_t kSleepAfterMs = 5 * 60 * 1000;
constexpr uint32_t kPauseBeforeLetterMs = 400; // between a redraw and the next letter
constexpr uint32_t kBatteryEveryMs = 60 * 1000; // on the start screen
