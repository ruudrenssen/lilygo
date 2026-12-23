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
struct Pace {
    uint32_t minGapMs, maxGapMs;
};
constexpr Pace kNormal = {30, 300}, kFast = {10, 40};
// A finger on the screen is reported every 10 ms or so. This long without a
// report means that it's gone, should the chip not say so itself.
constexpr uint32_t kLostMs = 100;

TouchDrvGT911 chip;
uint8_t address = 0;
bool found = false, down = false;
Pace pace = kNormal;
uint32_t lastReadMs = 0, lastReportMs = 0;
int16_t lastX = 0, lastY = 0;
volatile bool news = false;

void IRAM_ATTR onInterrupt() { news = true; }

// The driver can't tell "no finger" from "nothing new yet". The top bit of the
// chip's status register can.
bool hasReport() {
    Wire.beginTransmission(address);
    Wire.write(0x81);
    Wire.write(0x4E);
    if (Wire.endTransmission() != 0 || Wire.requestFrom(address, (uint8_t)1) != 1) return false;
    return Wire.read() & 0x80;
}

// Brings `down` up to date.
void update() {
    news = false;
    lastReadMs = millis();
    if (hasReport()) {
        lastReportMs = lastReadMs;
        down = chip.getPoint(&lastX, &lastY, 1) > 0;
    } else if (lastReadMs - lastReportMs >= kLostMs) {
        down = false;
    }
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
    if (!found || gap < pace.minGapMs || (!news && gap < pace.maxGapMs)) return false;
    const bool wasDown = down;
    update();
    x = lastX;
    y = lastY;
    return down && !wasDown;
}

bool fingerDown() { return down; }

void setFast(bool fast) { pace = fast ? kFast : kNormal; }

void flush() {
    if (!found) return;
    update(); // the chip keeps the oldest touch until it's read
    delay(30);
    update(); // a finger that's still there is not a new tap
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
