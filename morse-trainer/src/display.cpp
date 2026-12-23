#include "display.h"

#include <Arduino.h>
#include <string.h>

#include "changes.h"
#include "disc.h"
#include "ed047tc1.h"
#include "epd_driver.h"
#include "i2s_data_bus.h"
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

// The circles that swapDiscs() changed behind `current`'s back.
Disc swapped[2];
bool swapping = false;

constexpr size_t kLineBytes = EPD_WIDTH / 4;
constexpr int kMaxDiscRows = 64;
constexpr int kSwapFrames = 5, kSwapRowTime = 500; // time in 0.1 us, like epd_clear()

// Adds row `y` of a circle to what goes to the panel: 2 bits per pixel, 1 = darker,
// 2 = lighter, 0 = leave alone, with the halves of every 4 bytes swapped.
void addDiscRow(uint8_t *line, const Disc &d, int y, uint8_t direction) {
    if (y < d.y || y >= d.y + d.size) return;
    const int inset = discInset(d.size, y - d.y);
    for (int x = d.x + inset; x < d.x + d.size - inset; x++) line[(x / 4) ^ 2] |= (uint8_t)(direction << (2 * (x % 4)));
}

// Ends the metronome: normal power again, and everything in the circles counts
// as changed, so that show() draws it properly.
void settle() {
    if (!swapping) return;
    swapping = false;
    rest();
    for (const Disc &d : swapped)
        for (int y = d.y; y < d.y + d.size; y++)
            for (int i = d.x / 2; i <= (d.x + d.size - 1) / 2; i++) current[y * (EPD_WIDTH / 2) + i] ^= 0xFF;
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
    settle();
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

void swapDiscs(const Disc &toBlack, const Disc &toWhite) {
    if (!swapping) {
        // Stays on until settle(): switching it for every beat would also
        // interrupt the power of the buzzer and the button.
        epd_poweron();
        swapping = true;
    }
    swapped[0] = toBlack;
    swapped[1] = toWhite;
    const int top = min(toBlack.y, toWhite.y);
    const int bottom = max(toBlack.y + toBlack.size, toWhite.y + toWhite.size);
    static uint8_t lines[kMaxDiscRows][kLineBytes];
    if (bottom - top > kMaxDiscRows) return;
    memset(lines, 0, sizeof lines);
    for (int y = top; y < bottom; y++) {
        addDiscRow(lines[y - top], toBlack, y, 1);
        addDiscRow(lines[y - top], toWhite, y, 2);
    }
    for (int frame = 0; frame < kSwapFrames; frame++) {
        epd_start_frame();
        // Every row is sent while the one before it is being written, so the last
        // row needs one more. Two empty rows clear the panel's row memory; after
        // that the remaining rows can be skipped.
        for (int y = 0; y <= EPD_HEIGHT; y++) {
            const bool active = y >= top && y < bottom;
            const bool empty = y < 2 || y == bottom || y == bottom + 1;
            if (!active && !empty) {
                epd_skip();
                continue;
            }
            while (i2s_is_busy()) {} // there's one buffer: wait until it has been sent
            if (active) memcpy(epd_get_current_buffer(), lines[y - top], kLineBytes);
            else memset(epd_get_current_buffer(), 0, kLineBytes);
            epd_output_row(y > top && y <= bottom ? kSwapRowTime : 10);
        }
        epd_end_frame();
    }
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
