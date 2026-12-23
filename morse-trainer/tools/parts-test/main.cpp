// First test of the buzzer and the button, before the trainer itself.
//   pio run -e parts-test -t upload && pio device monitor
//
// Test 1 runs with the panel's high voltage off, the way the trainer works.
// Test 2 is the same with the panel fully on. When only test 2 makes sound, the
// sockets lose their power between screen updates.
#include <Arduino.h>

#include "../../src/config.h"
#include "../../src/fonts/text16.h"
#include "../../src/fonts/text24b.h"
#include "epd_driver.h"
#include "utilities.h"

namespace {

constexpr int kChannel = 0, kResolutionBits = 10;
constexpr int kPitches[] = {400, 600, 800, 1000, 2300};
constexpr uint32_t kButtonTestMs = 30000;

uint8_t *fb = nullptr;

void line(const GFXfont *font, int y, const char *s) {
    int32_t x = 40, cy = y;
    writeln(font, s, &x, &cy, fb);
}

void screen(int test, bool panelStaysOn) {
    char title[32];
    snprintf(title, sizeof title, "Parts test %d of 2", test);
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    line(&Text24b, 80, title);
    line(&Text16, 160, "1. You hear five beeps, twice: 400, 600, 800, 1000, 2300 Hz.");
    line(&Text16, 205, "    Which ones are clear and nice to listen to?");
    line(&Text16, 285, "2. Then you have 30 seconds to press the button.");
    line(&Text16, 330, "    It should beep for as long as you hold it.");
    line(&Text16, 450, "Press SENSOP_VN to go to the other test.");
    epd_poweron();
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), fb);
    if (!panelStaysOn) {
        epd_poweroff();
        epd_poweroff_all(); // high voltage off, the sockets should keep their 3.3 V
    }
}

void tone(int hz) {
    if (hz) ledcChangeFrequency(kChannel, hz, kResolutionBits);
    ledcWrite(kChannel, hz ? 1 << (kResolutionBits - 1) : 0);
}

// Waits; true when SENSOP_VN was pressed.
bool wait(uint32_t ms) {
    for (const uint32_t start = millis(); millis() - start < ms; delay(5))
        if (digitalRead(BUTTON_1) == LOW) return true;
    return false;
}

bool beeps() {
    for (int round = 0; round < 2; round++)
        for (int hz : kPitches) {
            Serial.printf("  beep at %d Hz\n", hz);
            tone(hz);
            const bool skip = wait(800);
            tone(0);
            if (skip || wait(400)) return true;
        }
    return false;
}

bool button() {
    Serial.println("  press the button now");
    int presses = 0;
    bool was = false;
    for (const uint32_t start = millis(); millis() - start < kButtonTestMs;) {
        const bool pressed = digitalRead(kKeyPin) == HIGH;
        if (pressed != was) {
            was = pressed;
            tone(pressed ? 600 : 0);
            if (pressed) Serial.printf("  pressed (%d), %lu s after the screen update\n", ++presses,
                                       (unsigned long)((millis() - start) / 1000 + 12));
        }
        if (wait(10)) break;
    }
    tone(0);
    Serial.printf("  %d presses seen\n", presses);
    return digitalRead(BUTTON_1) == LOW;
}

void run(int test, bool panelStaysOn) {
    Serial.printf("\nTest %d of 2: panel power %s\n", test, panelStaysOn ? "stays on" : "off between updates");
    screen(test, panelStaysOn);
    if (!beeps()) button();
    if (panelStaysOn) epd_poweroff();
    while (digitalRead(BUTTON_1) == LOW) delay(10);
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(300);
    pinMode(BUTTON_1, INPUT_PULLUP);
    pinMode(kKeyPin, INPUT_PULLDOWN);
    ledcSetup(kChannel, 600, kResolutionBits);
    ledcAttachPin(kBuzzerPin, kChannel);
    ledcWrite(kChannel, 0);
    fb = (uint8_t *)ps_malloc(EPD_WIDTH * EPD_HEIGHT / 2);
    if (!fb) {
        Serial.println("no memory for the screen");
        while (true) delay(1000);
    }
    epd_init();
}

void loop() {
    run(1, false);
    run(2, true);
}
