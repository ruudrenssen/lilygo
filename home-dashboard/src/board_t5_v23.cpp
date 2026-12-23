// LilyGo T5 4.7" e-paper V2.3 (ESP32-S3), the board without a case.
#include "board.h"

#include <Arduino.h>
#include <TouchDrvGT911.hpp>
#include <Wire.h>

#include "epd_driver.h"
#include "utilities.h"

namespace board {

const gpio_num_t kButton = (gpio_num_t)BUTTON_1;
const char *const kEmptyHint = "Laad op en druk op SENSOP_VN";

namespace {

// Volts at the battery. The divider (100k/100k on BATT_PIN) is only powered
// while the panel is on. Reads about 0 without a battery.
float readBatteryVolts() {
    epd_poweron();
    delay(10);
    uint32_t mv = 0;
    for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(BATT_PIN);
    epd_poweroff();
    return mv / 8 * 2 / 1000.0f;
}

// Touch isn't used any more (it can't wake the board from deep sleep), but the
// GT911 is told to sleep so it doesn't drain the battery. Its interrupt line
// (IO47) is held low through deep sleep to keep it asleep.
void sleepTouch() {
    gpio_hold_dis((gpio_num_t)TOUCH_INT);
    Wire.begin(BOARD_SDA, BOARD_SCL);
    pinMode(TOUCH_INT, OUTPUT);
    digitalWrite(TOUCH_INT, HIGH); // wakes it if it was asleep
    delay(50);
    // The reset pin is hard-wired, so the address can't be chosen: probe both.
    uint8_t addr = 0;
    for (uint8_t a : {0x14, 0x5D}) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) addr = a;
    }
    TouchDrvGT911 touch;
    touch.setPins(-1, TOUCH_INT);
    if (addr && touch.begin(Wire, addr, BOARD_SDA, BOARD_SCL)) {
        touch.sleep(); // drives IO47 low and sends the sleep command
    } else {
        Serial.println("[touch] GT911 not found");
        digitalWrite(TOUCH_INT, LOW); // at least don't leave its interrupt line high
    }
    gpio_hold_en((gpio_num_t)TOUCH_INT);
    gpio_deep_sleep_hold_en();
}

} // namespace

void begin() {
    epd_init();
    pinMode(BUTTON_1, INPUT_PULLUP);
    sleepTouch(); // first, so no path leaves the touch chip awake
}

home::BatteryView readBattery(home::BatteryHistory &history, home::BatteryState previous) {
    home::pushReading(history, readBatteryVolts());
    return home::batteryView(history, previous);
}

void show(const uint8_t *framebuffer) {
    epd_poweron();
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), const_cast<uint8_t *>(framebuffer));
    epd_poweroff();
}

void beforeSleep() {}

} // namespace board
