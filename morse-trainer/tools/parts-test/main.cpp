// First test of the buzzer and the button, before the trainer itself.
//   pio run -e parts-test -t upload && pio device monitor
//
// The sockets get their 3.3 V from the panel's power switch, so that stays on.
// After epd_poweroff_all() the buzzer is much fainter.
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

void screen() {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    line(&Text24b, 80, "Parts test");
    line(&Text16, 160, "1. You hear five beeps, twice: 400, 600, 800, 1000, 2300 Hz.");
    line(&Text16, 205, "    Which ones are clear and nice to listen to?");
    line(&Text16, 285, "2. Then you have 30 seconds to press the button.");
    line(&Text16, 330, "    It should beep for as long as you hold it.");
    line(&Text16, 450, "Press SENSOP_VN to start again.");
    epd_poweron();
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), fb);
    epd_poweroff();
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

void button() {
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
    Serial.println("\nParts test");
    screen();
    if (!beeps()) button();
    while (digitalRead(BUTTON_1) == LOW) delay(10);
}
