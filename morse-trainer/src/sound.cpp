#include "sound.h"

#include <Arduino.h>
#include <esp_timer.h>

#include "config.h"
#include "key_decoder.h"

namespace sound {

namespace {

constexpr int kChannel = 0, kResolutionBits = 10;
constexpr uint32_t kHalfDuty = 1 << (kResolutionBits - 1);
constexpr uint64_t kTickUs = 2000;

// Shared between the timer and the main loop, guarded by `lock`.
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
morse::Pattern pattern = {};
bool patternOn = false;
int step = 0;             // which part of the pattern; -1 = the silence before it
uint32_t stepEndsAt = 0;
bool keyOn = false;
morse::KeyDecoder key;

volatile bool touchKey = false;

// Only touched by the timer.
bool toneOn = false;
bool buttonWorks = false;

uint32_t nowMs() { return (uint32_t)(esp_timer_get_time() / 1000); }

void tick(void *) {
    const uint32_t now = nowMs();
    // A button that has read "pressed" ever since the start isn't one: ignore it,
    // or it would block tapping on the screen too.
    const bool high = digitalRead(kKeyPin) == HIGH;
    if (!high) buttonWorks = true;
    const bool pressed = (high && buttonWorks) || touchKey;
    bool tone = false;
    portENTER_CRITICAL(&lock);
    if (patternOn) {
        while (patternOn && (int32_t)(now - stepEndsAt) >= 0) {
            if (++step < pattern.count) stepEndsAt += pattern.ms[step];
            else patternOn = false;
        }
        tone = patternOn && step >= 0 && step % 2 == 0;
    } else if (keyOn) {
        key.sample(pressed, now);
        tone = key.down();
    }
    portEXIT_CRITICAL(&lock);
    if (tone != toneOn) {
        toneOn = tone;
        ledcWrite(kChannel, tone ? kHalfDuty : 0);
    }
}

} // namespace

void begin(int pitch) {
    pinMode(kKeyPin, INPUT_PULLDOWN); // reads "not pressed" when the button isn't connected
    ledcSetup(kChannel, pitch, kResolutionBits);
    ledcAttachPin(kBuzzerPin, kChannel);
    ledcWrite(kChannel, 0);
    esp_timer_create_args_t args = {};
    args.callback = tick;
    args.name = "morse";
    esp_timer_handle_t timer;
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, kTickUs));
}

void setPitch(int hz) { ledcChangeFrequency(kChannel, hz, kResolutionBits); }

void play(const morse::Pattern &p, uint32_t delayMs) {
    portENTER_CRITICAL(&lock);
    pattern = p;
    step = -1;
    stepEndsAt = nowMs() + delayMs;
    patternOn = true;
    portEXIT_CRITICAL(&lock);
}

void beep() {
    morse::Pattern p = {};
    p.ms[0] = 300;
    p.count = 1;
    play(p, 0);
}

bool playing() {
    portENTER_CRITICAL(&lock);
    const bool on = patternOn;
    portEXIT_CRITICAL(&lock);
    return on;
}

void listenToKey(int wpm) {
    portENTER_CRITICAL(&lock);
    key.begin(wpm);
    keyOn = true;
    portEXIT_CRITICAL(&lock);
}

void setTouchKey(bool down) { touchKey = down; }

bool awaitingKey() {
    portENTER_CRITICAL(&lock);
    const bool waiting = keyOn && !patternOn;
    portEXIT_CRITICAL(&lock);
    return waiting;
}

bool keyDown() {
    portENTER_CRITICAL(&lock);
    const bool down = keyOn && key.down();
    portEXIT_CRITICAL(&lock);
    return down;
}

bool takeLetter(char *code, size_t len) {
    portENTER_CRITICAL(&lock);
    const bool got = keyOn && key.take(code, len);
    portEXIT_CRITICAL(&lock);
    return got;
}

void stop() {
    portENTER_CRITICAL(&lock);
    patternOn = false;
    keyOn = false;
    portEXIT_CRITICAL(&lock);
    delay(5); // lets the timer switch the buzzer off
}

} // namespace sound
