#include "touch_input.h"

#include <Arduino.h>
#include <TouchDrvGT911.hpp>
#include <Wire.h>

#include "epd_driver.h"
#include "utilities.h"

namespace touch_input {

namespace {

// Reading the GT911 too often upsets it (LilyGo-EPD47 issue #143), so it's read
// when its interrupt line says there's something new, and now and then to be sure.
constexpr uint32_t kMinGapMs = 30, kMaxGapMs = 300;

TouchDrvGT911 chip;
bool found = false, fingerDown = false;
uint32_t lastReadMs = 0;
volatile bool news = false;

void IRAM_ATTR onInterrupt() { news = true; }

bool readChip(int16_t &x, int16_t &y) {
    news = false;
    lastReadMs = millis();
    return chip.getPoint(&x, &y, 1) > 0;
}

} // namespace

bool begin() {
    gpio_hold_dis((gpio_num_t)TOUCH_INT); // held low during deep sleep, see sleep()
    gpio_deep_sleep_hold_dis();
    Wire.begin(BOARD_SDA, BOARD_SCL);
    pinMode(TOUCH_INT, OUTPUT);
    digitalWrite(TOUCH_INT, HIGH); // wakes it
    // The reset pin is hard-wired, so the address can't be chosen: probe both.
    // After deep sleep it needs up to a second before it answers.
    uint8_t address = 0;
    for (int tries = 0; tries < 30 && !address; tries++) {
        delay(50);
        for (uint8_t a : {0x14, 0x5D}) {
            Wire.beginTransmission(a);
            if (Wire.endTransmission() == 0) address = a;
        }
    }
    chip.setPins(-1, TOUCH_INT);
    if (!address || !chip.begin(Wire, address, BOARD_SDA, BOARD_SCL)) return false;
    chip.setMaxCoordinates(EPD_WIDTH, EPD_HEIGHT);
    chip.setSwapXY(true);
    chip.setMirrorXY(false, true);
    attachInterrupt(TOUCH_INT, onInterrupt, CHANGE);
    found = true;
    return true;
}

bool readTap(int &x, int &y) {
    const uint32_t gap = millis() - lastReadMs;
    if (!found || gap < kMinGapMs || (!news && gap < kMaxGapMs)) return false;
    int16_t px, py;
    const bool down = readChip(px, py);
    const bool landed = down && !fingerDown;
    fingerDown = down;
    if (landed) {
        x = px;
        y = py;
    }
    return landed;
}

void flush() {
    if (!found) return;
    int16_t x, y;
    readChip(x, y); // the chip keeps the oldest touch until it's read
    delay(kMinGapMs);
    fingerDown = readChip(x, y); // still there: not a new tap
}

void sleep() {
    detachInterrupt(TOUCH_INT);
    if (found) {
        chip.sleep(); // drives the interrupt line low and sends the sleep command
    } else {
        pinMode(TOUCH_INT, OUTPUT);
        digitalWrite(TOUCH_INT, LOW);
    }
    gpio_hold_en((gpio_num_t)TOUCH_INT);
    gpio_deep_sleep_hold_en();
}

} // namespace touch_input
