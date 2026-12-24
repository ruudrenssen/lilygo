// LilyGo T5 E-Paper S3 Pro (H752-01, ESP32-S3), the board with a case, LoRa and GPS.
//
// Same 960x540 panel as the V2.3, but driven through a TPS65185 power chip and
// a PCA9535 port expander, so FastEPD does the panel work here. LilyGo-EPD47 is
// only used for drawing into the framebuffer: never call its epd_init() or
// epd_power*() on this board, they drive pins that mean something else here.
// Pins: docs/pinmap.md in github.com/Xinyuan-LilyGO/T5S3-4.7-e-paper-PRO.
#include "board.h"

#include <Arduino.h>
#include <FastEPD.h>
#include <TouchDrvGT911.hpp>
#include <Wire.h>
#include <driver/rtc_io.h>
#include <esp_system.h>

#include "config.h"
#include "panel4bpp.h"

namespace board {

const gpio_num_t kButton = GPIO_NUM_0; // BOOT
const char *const kEmptyHint = "Laad op en druk op BOOT";

namespace {

constexpr int kSda = 39, kScl = 40;
constexpr int kTouchInt = 3, kTouchRst = 9, kLoraRst = 1, kFrontLight = 11;
constexpr int kWidth = 960, kHeight = 540;

// I2C addresses.
constexpr uint8_t kExpander = 0x20, kGauge = 0x55, kTouch = 0x5D, kCharger = 0x6B;

// PCA9535 pins, numbered 0-15 over both ports as FastEPD does.
constexpr uint8_t kExpanderButton = 10; // the board's other button

// 16 gray levels in 8 passes, for a panel that was just cleared to white:
// 1 pushes towards black, 2 towards white. FastEPD's own table for the ED047TC1
// panel (in the M5Stack PaperS3), Apache 2.0, (c) BitBank Software.
const uint8_t kGrays[16 * 8] = {
    1, 1, 1, 1, 1, 1, 1, 1, //  0 black
    2, 2, 1, 1, 2, 1, 1, 1, //  1
    2, 2, 1, 1, 1, 1, 2, 1, //  2
    2, 2, 1, 1, 2, 2, 1, 1, //  3
    2, 2, 2, 2, 1, 1, 2, 1, //  4
    2, 2, 1, 1, 1, 2, 2, 1, //  5
    2, 2, 1, 1, 2, 1, 1, 2, //  6
    2, 2, 2, 1, 2, 1, 1, 2, //  7
    2, 2, 2, 2, 2, 1, 2, 1, //  8
    1, 1, 1, 1, 1, 1, 2, 2, //  9
    2, 2, 1, 1, 1, 1, 2, 2, // 10
    1, 1, 1, 1, 2, 1, 2, 2, // 11
    2, 2, 1, 1, 2, 1, 2, 2, // 12
    2, 1, 1, 2, 2, 1, 2, 2, // 13
    2, 2, 1, 2, 2, 1, 2, 2, // 14
    2, 2, 2, 2, 2, 2, 2, 2, // 15 white
};

FASTEPD panel;
bool panelReady = false;

// ------------------------------------------------------------ I2C

bool readRegisters(uint8_t addr, uint8_t reg, uint8_t *out, size_t n) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(addr, (uint8_t)n) != n) return false;
    for (size_t i = 0; i < n; i++) out[i] = Wire.read();
    return true;
}

bool writeRegister(uint8_t addr, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool changeBits(uint8_t addr, uint8_t reg, uint8_t mask, uint8_t bits) {
    uint8_t v;
    return readRegisters(addr, reg, &v, 1) && writeRegister(addr, reg, (uint8_t)((v & ~mask) | bits));
}

// ------------------------------------------------------------ parts

// Drives a pin low and keeps it there through deep sleep. RTC pins (IO0-21) only.
void holdLow(int pin) {
    gpio_hold_dis((gpio_num_t)pin);
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    gpio_hold_en((gpio_num_t)pin);
}

// LoRa and GPS share one power switch (expander pin 0).
void radiosOff() {
    if (!writeRegister(kExpander, 0x02, 0x00) || !writeRegister(kExpander, 0x06, 0xFE))
        Serial.println("[radio] port expander not found");
    holdLow(kLoraRst);
}

// Told to sleep, then kept in reset, like LilyGo's factory firmware does.
void sleepTouch() {
    gpio_hold_dis((gpio_num_t)kTouchRst);
    TouchDrvGT911 touch;
    touch.setPins(kTouchRst, kTouchInt);
    if (touch.begin(Wire, kTouch, kSda, kScl)) touch.sleep();
    else Serial.println("[touch] GT911 not found");
    holdLow(kTouchRst);
}

// The BQ25896 starts at 2 A, more than the 1500 mAh battery should get, and
// falls back to that when its watchdog isn't fed, which it can't be in deep sleep.
void setUpCharger() {
    const bool ok = changeBits(kCharger, 0x07, 0x30, 0x00) &&  // watchdog off
                    changeBits(kCharger, 0x04, 0x7F, 1024 / 64) && // charge at 1024 mA, as LilyGo does
                    changeBits(kCharger, 0x02, 0xC0, 0x00);    // its voltage meter off, saves power
    if (!ok) Serial.println("[batterij] charger not found");
}

bool startPanel() {
    if (panelReady) return true;
    // Pin-compatible with the EPDiy V7 board, except that its expander pin 10 is
    // a button here. FastEPD's BB_PANEL_LILYGO_T5PRO is for a different board.
    int rc = panel.initPanel(BB_PANEL_EPDIY_V7);
    if (rc == BBEP_SUCCESS) rc = panel.setPanelSize(kWidth, kHeight, BB_PANEL_FLAG_NONE, PANEL_VCOM_MV);
    if (rc == BBEP_SUCCESS) rc = panel.setCustomMatrix(kGrays, sizeof kGrays);
    if (rc == BBEP_SUCCESS) rc = panel.setMode(BB_MODE_4BPP);
    // Driven low it would leak 0.3 mA through the button's pull-up, all through deep sleep.
    panel.ioPinMode(kExpanderButton, INPUT);
    if (rc != BBEP_SUCCESS) {
        Serial.printf("[screen] panel setup failed (%d)\n", rc);
        return false;
    }
    panelReady = true;
    return true;
}

} // namespace

void begin() {
    gpio_deep_sleep_hold_dis(); // LilyGo's factory firmware may have left pins held
    // FastEPD drives IO0 while it sends data, so don't start with BOOT still
    // held from the wake.
    rtc_gpio_deinit(kButton);
    pinMode(kButton, INPUT_PULLUP);
    for (uint32_t t = millis(); digitalRead(kButton) == LOW && millis() - t < 5000;) delay(10);

    holdLow(kFrontLight);
    Wire.begin(kSda, kScl, 400000);
    radiosOff();
    // After deep sleep the touch chip is still being held in reset.
    if (esp_reset_reason() != ESP_RST_DEEPSLEEP) sleepTouch();
    setUpCharger();
}

home::BatteryView readBattery(home::BatteryHistory &history, home::BatteryState) {
    uint8_t mv[2] = {0, 0}, status = 0;
    if (!readRegisters(kGauge, 0x08, mv, 2)) Serial.println("[batterij] fuel gauge not found");
    if (!readRegisters(kCharger, 0x0B, &status, 1)) status = 0;
    home::pushReading(history, (mv[0] | mv[1] << 8) / 1000.0f);
    return home::batteryView(history, home::bq25896Charge(status));
}

#if POWER_METER
power::Reading readPower() {
    uint8_t used[2] = {0, 0}, status = 0;
    const bool ok = readRegisters(kGauge, 0x22, used, 2) && readRegisters(kCharger, 0x0B, &status, 1);
    if (!ok) Serial.println("[meter] fuel gauge or charger not found");
    const bool usb = home::bq25896Charge(status) != home::Charge::NoUsb;
    return {ok, usb, (uint16_t)(used[0] | used[1] << 8)};
}
#endif

void show(const uint8_t *framebuffer) {
    if (!startPanel()) return;
    toFastEpd4bpp(framebuffer, panel.currentBuffer(), kWidth * kHeight / 2, SCREEN_UPSIDE_DOWN);
    const int rc = panel.fullUpdate(CLEAR_SLOW);
    if (rc != BBEP_SUCCESS) Serial.printf("[screen] update failed (%d)\n", rc);
}

void beforeSleep() {
    if (panelReady) {
        panel.deInit(); // also puts the panel's power chip to sleep
        panelReady = false;
    }
    pinMode(kButton, INPUT_PULLUP); // FastEPD used it as an output
}

} // namespace board
