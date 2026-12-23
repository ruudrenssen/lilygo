// Morse trainer for the LilyGo T5 4.7" e-paper board without a case (ESP32-S3),
// with a Grove buzzer and a Grove button. What to teach is decided in lib/morse;
// this file connects it to the panel, touch, buzzer and button.

#ifndef BOARD_HAS_PSRAM
#error "This firmware needs PSRAM (OPI). Build with the t5-s3 env in platformio.ini."
#endif

#include <Arduino.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

#include "battery.h"
#include "config.h"
#include "display.h"
#include "key_decoder.h"
#include "layout.h"
#include "sound.h"
#include "store.h"
#include "screen_text.h"
#include "touch_input.h"
#include "trainer.h"
#include "ui.h"
#include "utilities.h"

namespace {

// Kept across deep sleep.
RTC_DATA_ATTR home::BatteryHistory batteryHistory;
RTC_DATA_ATTR home::BatteryState batteryState;

uint32_t randomBelow(uint32_t below) { return esp_random() % below; }

morse::Progress progress;
morse::Trainer *trainer = nullptr;
ui::Extras extras;
bool keyFinger = false; // a finger is on the Send screen, outside Stop
uint32_t lastActivityMs = 0, lastBatteryMs = 0;

void draw(bool all) {
    ui::render(display::canvas(), trainer->view(), extras);
    display::show(all);
}

// The metronome on the Send screen: the dash jumps once per beat, and a beat is as
// long as a dot. A Morse dash is three of them.
void beat() {
    static bool running = false, right = false;
    static uint32_t nextMs = 0;
    const morse::View &v = trainer->view();
    if (v.screen != morse::Screen::Send || !sound::awaitingKey()) {
        running = false;
        return;
    }
    const uint32_t now = millis(), length = (uint32_t)morse::unitMs(morse::sendWpm(v.method, v.unlocked));
    if (!running) {
        running = true;
        right = false; // as drawn by ui::render
        nextMs = now + length;
    }
    if ((int32_t)(now - nextMs) < 0) return;
    nextMs += length;
    if ((int32_t)(now - nextMs) >= 0) nextMs = now + length; // fell behind
    right = !right;
    const ui::Rect on = ui::beatDash(right), off = ui::beatDash(!right);
    display::swapBars({on.x, on.y, on.w, on.h}, {off.x, off.y, off.w, off.h});
}

void deepSleep() {
    touch_input::sleep();
    display::off();
    Serial.println("[sleep] until SENSOP_VN is pressed");
    Serial.flush();
    while (digitalRead(BUTTON_1) == LOW) delay(10); // or it would wake at once
    const gpio_num_t button = (gpio_num_t)BUTTON_1;
    rtc_gpio_pullup_en(button);
    rtc_gpio_pulldown_dis(button);
    esp_sleep_enable_ext0_wakeup(button, 0);
    esp_deep_sleep_start();
}

void goToSleep() {
    sound::stop();
    trainer->goHome();
    trainer->take();
    store::save(progress);
    extras.asleep = true;
    draw(true);
    deepSleep();
}

// Sleeps, and doesn't come back, when the battery is empty.
void checkBattery() {
    lastBatteryMs = millis();
    home::pushReading(batteryHistory, display::readBatteryVolts());
    extras.battery = home::batteryView(batteryHistory, batteryState);
    batteryState = extras.battery.state;
    if (batteryState != home::BatteryState::Empty) return;
    sound::stop();
    store::save(progress);
    ui::renderMessage(display::canvas(), text::kBatteryEmpty, text::kBatteryEmptyHint);
    display::show(true);
    deepSleep();
}

// Does what the trainer asks for, in an order that never redraws while a letter
// plays or is being tapped.
void carryOut(const morse::Effects &e) {
    if (e.stop || e.redraw) sound::stop();
    if (e.save) {
        store::save(progress);
        sound::setPitch(progress.pitch);
    }
    if (e.redraw) {
        static morse::Screen shown = morse::Screen::Settings; // anything but the first one, Start
        const morse::Screen s = trainer->view().screen;
        if (s != shown && (s == morse::Screen::Start || s == morse::Screen::Result)) checkBattery();
        shown = s;
        draw(false);
        touch_input::flush();
    }
    if (e.play) sound::play(morse::patternFor(e.play, e.wpm), e.redraw ? kPauseBeforeLetterMs : 0);
    if (e.beep) sound::beep();
    if (e.key) sound::listenToKey(e.keyWpm);
    if (e.redraw) lastActivityMs = millis();
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(300);
    Serial.println("\nMorse trainer");
    rtc_gpio_deinit((gpio_num_t)BUTTON_1); // back to a normal pin after deep sleep
    pinMode(BUTTON_1, INPUT_PULLUP);

    if (!display::begin()) {
        Serial.println("no memory for the screen");
        while (true) delay(1000);
    }
    progress = store::load();
    sound::begin(progress.pitch);
    if (!touch_input::begin()) {
        Serial.println("[touch] GT911 not found");
        ui::renderMessage(display::canvas(), text::kNoTouch, text::kNoTouchHint);
        display::show(true);
        deepSleep();
    }
    static morse::Trainer theTrainer(progress, randomBelow);
    trainer = &theTrainer;
    carryOut(trainer->take());
}

void loop() {
    int x, y;
    touch_input::setFast(trainer->view().screen == morse::Screen::Send);
    const bool tapped = touch_input::readTap(x, y);
    if (tapped) keyFinger = ui::inKeyArea(trainer->view(), x, y);
    if (!touch_input::fingerDown()) keyFinger = false;
    sound::setTouchKey(keyFinger);
    if (tapped && !keyFinger) {
        const morse::Tap tap = ui::hit(trainer->view(), x, y);
        Serial.printf("[touch] %d,%d: action %d\n", x, y, (int)tap.action);
        lastActivityMs = millis();
        trainer->tap(tap);
        carryOut(trainer->take());
    }

    char code[morse::KeyDecoder::kMaxMarks + 1];
    if (sound::keyDown()) lastActivityMs = millis();
    if (sound::takeLetter(code, sizeof code)) {
        Serial.printf("[key] %s\n", code);
        trainer->sent(code);
        carryOut(trainer->take());
    }

    beat();
    if (millis() - lastActivityMs >= kSleepAfterMs) goToSleep();
    if (trainer->view().screen == morse::Screen::Start && millis() - lastBatteryMs >= kBatteryEveryMs) checkBattery();
    delay(5);
}
