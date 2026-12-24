// What differs between the boards this dashboard runs on. Each PlatformIO env
// compiles one of board_t5_v23.cpp (t5-s3) and board_t5_pro.cpp (t5-pro).
#pragma once

#include <driver/gpio.h>
#include <stdint.h>

#include "battery.h"
#include "config.h"
#if POWER_METER
#include "powermeter.h"
#endif

namespace board {

extern const gpio_num_t kButton;    // refreshes; wakes the board from deep sleep (active low)
extern const char *const kEmptyHint; // second line of the "Batterij leeg" screen

// Prepares the hardware and puts the touch chip, which isn't used, to sleep.
void begin();

// Reads the battery into `history` and says what the icon should show.
// `previous` is the state shown after the last wake.
home::BatteryView readBattery(home::BatteryHistory &history, home::BatteryState previous);

#if POWER_METER
// The fuel gauge's charge counter; only the T5 E-Paper S3 Pro has one.
power::Reading readPower();
#endif

// Clears the panel and draws a 960x540 framebuffer (LilyGo-EPD47 4-bit layout).
void show(const uint8_t *framebuffer);

// Turns off what would drain the battery. After this, kButton can be read.
void beforeSleep();

} // namespace board
