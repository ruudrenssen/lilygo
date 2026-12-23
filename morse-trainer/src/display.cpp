#include "display.h"

#include <Arduino.h>
#include <string.h>

#include "changes.h"
#include "epd_driver.h"
#include "utilities.h"

namespace display {

namespace {

constexpr size_t kBytes = EPD_WIDTH * EPD_HEIGHT / 2;

uint8_t *next = nullptr;    // being drawn
uint8_t *current = nullptr; // on the panel
uint8_t *erase = nullptr;   // pixels to make white, see changes.h
uint8_t *fresh = nullptr;   // pixels to draw
bool known = false;         // `current` matches the panel

// High voltage off, but the board's 3.3 V switch stays on: the sockets with the
// buzzer and button get their power from it.
void rest() {
    epd_poweroff();
    epd_poweroff_all();
}

// Draws rows of a full-width picture. White pixels in it are left as they are.
void push(uint8_t *picture, const morse::Changes &c, DrawMode_t mode) {
    epd_draw_image({0, c.top, EPD_WIDTH, c.rows}, picture + c.top * (EPD_WIDTH / 2), mode);
}

} // namespace

bool begin() {
    next = (uint8_t *)ps_malloc(kBytes);
    current = (uint8_t *)ps_malloc(kBytes);
    erase = (uint8_t *)ps_malloc(kBytes);
    fresh = (uint8_t *)ps_malloc(kBytes);
    if (!next || !current || !erase || !fresh) return false;
    epd_init();
    rest();
    return true;
}

uint8_t *canvas() { return next; }

void show(bool all) {
    if (all || !known) {
        epd_poweron();
        epd_clear();
        epd_draw_grayscale_image(epd_full_screen(), next);
        rest();
    } else {
        const morse::Changes c = morse::findChanges(current, next, EPD_WIDTH, EPD_HEIGHT, erase, fresh);
        if (!c.rows) return;
        epd_poweron();
        if (c.erase) push(erase, c, WHITE_ON_WHITE);
        if (c.draw) push(fresh, c, BLACK_ON_WHITE);
        rest();
    }
    memcpy(current, next, kBytes);
    known = true;
}

float readBatteryVolts() {
    epd_poweron(); // the voltage divider (100k/100k) only has power while the panel does
    delay(10);
    uint32_t mv = 0;
    for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(BATT_PIN);
    rest();
    return mv / 8 * 2 / 1000.0f;
}

void off() { epd_poweroff(); }

} // namespace display
