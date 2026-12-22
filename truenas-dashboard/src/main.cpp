// TrueNAS dashboard for the LilyGo T5 4.7" e-paper (ESP32-S3).
//
// Every REFRESH_MINUTES the board connects to TrueNAS over its WebSocket
// JSON-RPC API, reads pools, alerts and live system stats, and redraws the
// panel. Touch: tap the alerts box for the full alert list, tap anywhere else
// to refresh now. The button next to the USB port (IO21) also refreshes.

#ifndef BOARD_HAS_PSRAM
#error "This firmware needs PSRAM (OPI). Build with the t5-s3 env in platformio.ini."
#endif

#include <Arduino.h>
#include <TouchDrvGT911.hpp>
#include <WiFi.h>
#include <Wire.h>
#include <time.h>

#include "config.h"
#include "epd_driver.h"
#include "nas_model.h"
#include "truenas_client.h"
#include "ui.h"
#include "utilities.h"

// The TLS handshake runs on the loop task; its default 8 KB stack overflows
// ("Stack canary watchpoint triggered (loopTask)").
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {

uint8_t *framebuffer = nullptr;
TouchDrvGT911 touch;
bool touchOk = false;
TrueNasClient truenas;

nas::Snapshot snapshot;
ui::Status status;
ui::View view = ui::View::Dashboard;

uint32_t lastRefreshMs = 0;
uint32_t nextTouchPollMs = 0;
bool refreshNow = true;

void nowHHMM(char *buf, size_t len) {
    struct tm t;
    if (getLocalTime(&t, 0)) strftime(buf, len, "%H:%M", &t);
    else snprintf(buf, len, "--:--");
}

float readBatteryVolts() {
    // Divider halves the battery voltage. Reads ~0 when powered from USB only.
    uint32_t mv = analogReadMilliVolts(BATT_PIN);
    return mv * 2 / 1000.0f;
}

// Renders the current view and pushes it to the panel (full refresh).
void redraw() {
    epd_poweron(); // the battery divider is only powered while the panel is on
    delay(10);
    status.batteryVolts = readBatteryVolts();
    status.rssi = WiFi.isConnected() ? WiFi.RSSI() : 0;

    if (!status.haveData) {
        const char *detail = status.error[0] ? status.error : TRUENAS_HOST;
        ui::renderMessage(framebuffer, status.attemptTime[0] ? "Cannot load TrueNAS data" : "Connecting...",
                          detail);
    } else if (view == ui::View::Alerts) {
        ui::renderAlerts(framebuffer, snapshot, status);
    } else {
        ui::renderDashboard(framebuffer, snapshot, status);
    }
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), framebuffer);
    epd_poweroff();
}

void showMessage(const char *title, const char *detail) {
    epd_poweron();
    ui::renderMessage(framebuffer, title, detail);
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), framebuffer);
    epd_poweroff();
}

bool ensureWiFi(uint32_t timeoutMs) {
    if (WiFi.isConnected()) return true;
    Serial.printf("[wifi] connecting to %s\n", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    uint32_t start = millis();
    while (!WiFi.isConnected() && millis() - start < timeoutMs) delay(200);
    if (WiFi.isConnected()) {
        Serial.printf("[wifi] connected, IP %s, RSSI %d\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
        configTzTime(TIMEZONE, NTP_SERVER);
    } else {
        Serial.println("[wifi] connect failed");
    }
    return WiFi.isConnected();
}

void refresh() {
    nowHHMM(status.attemptTime, sizeof status.attemptTime);
    if (!ensureWiFi(20000)) {
        status.lastFetchOk = false;
        snprintf(status.error, sizeof status.error, "WiFi \"%s\" not reachable", WIFI_SSID);
    } else {
        // Give NTP a moment on the first run so the timestamp is real.
        struct tm t;
        if (!getLocalTime(&t, 3000)) Serial.println("[time] no NTP time yet");
        nowHHMM(status.attemptTime, sizeof status.attemptTime);

        nas::Snapshot fresh;
        char err[96];
        uint32_t start = millis();
        if (truenas.fetch(fresh, err, sizeof err)) {
            snapshot = fresh;
            status.haveData = true;
            status.lastFetchOk = true;
            status.error[0] = '\0';
            strncpy(status.dataTime, status.attemptTime, sizeof status.dataTime);
            Serial.printf("[truenas] ok in %lu ms: %u pools, %u alerts, realtime=%d\n",
                          (unsigned long)(millis() - start), (unsigned)snapshot.poolCount,
                          (unsigned)snapshot.alertTotal, snapshot.haveRealtime);
        } else {
            status.lastFetchOk = false;
            strncpy(status.error, err, sizeof status.error - 1);
            Serial.printf("[truenas] failed: %s\n", err);
        }
    }
    view = ui::View::Dashboard;
    redraw();
    lastRefreshMs = millis();
}

void setupTouch() {
    // After waking from deep sleep the GT911 needs a moment before it answers.
    if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED) delay(1000);
    Wire.begin(BOARD_SDA, BOARD_SCL);
    pinMode(TOUCH_INT, OUTPUT);
    digitalWrite(TOUCH_INT, HIGH);

    // The reset pin is hard-wired, so the address can't be chosen: probe both.
    uint8_t addr = 0;
    for (uint8_t a : {0x14, 0x5D}) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) addr = a;
    }
    if (!addr) {
        Serial.println("[touch] GT911 not found, touch disabled (button still works)");
        return;
    }
    touch.setPins(-1, TOUCH_INT);
    if (!touch.begin(Wire, addr, BOARD_SDA, BOARD_SCL)) {
        Serial.println("[touch] GT911 init failed, touch disabled");
        return;
    }
    touch.setMaxCoordinates(EPD_WIDTH, EPD_HEIGHT);
    touch.setSwapXY(true);
    touch.setMirrorXY(false, true);
    touchOk = true;
}

void handleTap(int x, int y) {
    Serial.printf("[touch] tap at %d,%d\n", x, y);
    if (view == ui::View::Alerts) {
        view = ui::View::Dashboard; // back, using the data we already have
        redraw();
    } else if (status.haveData && ui::hitAlertsBox(x, y)) {
        view = ui::View::Alerts;
        redraw();
    } else {
        refreshNow = true;
    }
}

void pollInput() {
    uint32_t now = millis();
    if ((int32_t)(now - nextTouchPollMs) < 0) return;
    // Polling the GT911 too often upsets it (LilyGo-EPD47 issue #143).
    nextTouchPollMs = now + 300;

    if (digitalRead(BUTTON_1) == LOW) {
        refreshNow = true;
        nextTouchPollMs = now + 1000;
        return;
    }
    if (!touchOk) return;
    int16_t x, y;
    if (touch.getPoint(&x, &y, 1)) {
        handleTap(x, y);
        // Ignore the rest of this tap (the redraw takes ~1 s anyway).
        nextTouchPollMs = millis() + 800;
    }
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(300);
    Serial.println("\nTrueNAS dashboard");

    framebuffer = (uint8_t *)ps_calloc(1, EPD_WIDTH * EPD_HEIGHT / 2);
    if (!framebuffer) {
        Serial.println("framebuffer allocation failed");
        while (true) delay(1000);
    }
    epd_init();
    pinMode(BUTTON_1, INPUT_PULLUP);
    setupTouch();

    truenas.configure(TRUENAS_HOST, TRUENAS_PORT, TRUENAS_API_PATH, TRUENAS_USE_TLS,
                      TRUENAS_USER, TRUENAS_API_KEY);
    showMessage("Connecting...", WIFI_SSID);
}

void loop() {
    pollInput();
    if (refreshNow || millis() - lastRefreshMs >= REFRESH_MINUTES * 60UL * 1000UL) {
        refreshNow = false;
        refresh();
    }
    delay(20);
}
