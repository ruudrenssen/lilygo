// Home dashboard for the LilyGo T5 4.7" e-paper (ESP32-S3).
//
// Shows upcoming waste pickups (RD4), today's weather (Open-Meteo), the
// electricity price for the next 16 hours (dynamisch-tarief.nl), whether the
// two internet lines on the UniFi gateway are up, and the battery state.
//
// Runs on battery: every wake is one pass through setup(). It reads the battery,
// connects, fetches what's due, redraws the whole screen and goes back to deep
// sleep until one minute past the next quarter (REFRESH_MINUTES). Prices and the
// internet lines are fetched every wake, the weather hourly, the waste calendar
// once a day. The button labelled SENSOP_VN (IO21) wakes the board and fetches
// everything. The last good data is kept in RTC memory (see sleep_state.h).

#ifndef BOARD_HAS_PSRAM
#error "This firmware needs PSRAM (OPI). Build with the t5-s3 env in platformio.ini."
#endif

#include <Arduino.h>
#include <TouchDrvGT911.hpp>
#include <WiFi.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_sntp.h>
#include <string.h>
#include <time.h>

#include "battery.h"
#include "config.h"
#include "epd_driver.h"
#include "home_model.h"
#include "fetch.h"
#include "schedule.h"
#include "sleep_state.h"
#include "ui.h"
#include "utilities.h"

// TLS needs more stack than the default 8 KB loop task.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

// The saved state as raw bytes: RTC_NOINIT keeps it across deep sleep and is
// never initialised by the startup code (SavedState has constructors, so it
// can't live in RTC_DATA_ATTR itself). Checked with savedStateValid().
RTC_NOINIT_ATTR static uint32_t rtcState[(sizeof(home::SavedState) + 3) / 4];

namespace {

using namespace home;

uint8_t *framebuffer = nullptr;
SavedState st; // working copy in RAM

const FetchConfig fetchConfig = {RD4_POSTCODE, RD4_HOUSE_NUMBER, RD4_HOUSE_EXT, WEATHER_LAT, WEATHER_LON,
                                 WEATHER_ICON_HOURS, UNIFI_HOST, UNIFI_API_KEY};
Fetcher fetcher(fetchConfig, st);

// ------------------------------------------------------------ time

bool timeValid() { return time(nullptr) > 1700000000; }

struct LocalNow {
    int64_t utc;
    Ymd today;
    int hour, minute;
    int32_t offset; // local - UTC, seconds
};

LocalNow localAt(time_t t) {
    LocalNow n;
    struct tm lt;
    localtime_r(&t, &lt);
    n.utc = t;
    n.today = {lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday};
    n.hour = lt.tm_hour;
    n.minute = lt.tm_min;
    int64_t localSecs = (int64_t)daysFromCivil(n.today) * 86400 + lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec;
    n.offset = (int32_t)(localSecs - n.utc);
    return n;
}

LocalNow localNow() { return localAt(time(nullptr)); }

// ------------------------------------------------------------ WiFi

// Connects and syncs the clock, giving up after WIFI_TIMEOUT_MS.
bool connectWifi() {
    const uint32_t start = millis();
    Serial.printf("[wifi] connecting to %s\n", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (!WiFi.isConnected() && millis() - start < WIFI_TIMEOUT_MS) delay(50);
    if (!WiFi.isConnected()) {
        Serial.println("[wifi] no connection");
        return false;
    }
    Serial.printf("[wifi] connected in %u ms, RSSI %d\n", (unsigned)(millis() - start), WiFi.RSSI());
    // The RTC keeps time across deep sleep; NTP corrects its drift every wake.
    // With a clock that's already set, don't wait long for that correction.
    configTzTime(TIMEZONE, NTP_SERVER);
    const uint32_t ntpStart = millis();
    const uint32_t ntpLimit = timeValid() ? 3000 : WIFI_TIMEOUT_MS;
    while (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED && millis() - ntpStart < ntpLimit) delay(50);
    return true;
}

// ------------------------------------------------------------ battery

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

// ------------------------------------------------------------ drawing

void push() {
    epd_poweron();
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), framebuffer);
    epd_poweroff();
}

void showMessage(const char *title, const char *detail) {
    ui::renderMessage(framebuffer, title, detail);
    push();
}

void redraw(const LocalNow &n, const BatteryView &battery) {
    ui::ScreenData d;
    d.today = n.today;
    d.hour = n.hour;
    d.utcOffsetSec = n.offset;
    snprintf(d.updated, sizeof d.updated, "%02d:%02d", n.hour, n.minute);
    d.agenda = &fetcher.agenda();
    d.weather = &st.weather;
    d.prices = &st.prices;
    d.nowUtc = n.utc;
    d.wan = st.wan;
    d.fresh = st.fresh;
    d.wifiOk = WiFi.isConnected();
    d.place = WEATHER_PLACE;
    d.wan1Name = WAN1_NAME;
    d.wan2Name = WAN2_NAME;
    d.battery = battery;
    ui::renderHome(framebuffer, d);
    push();
    Serial.printf("[screen] redrawn at %s\n", d.updated);
}

// ------------------------------------------------------------ touch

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

// ------------------------------------------------------------ saved state

bool restoreState() {
    memcpy(static_cast<void *>(&st), rtcState, sizeof st);
    return savedStateValid(st);
}

[[noreturn]] void sleepNow(int64_t seconds, bool timer) {
    if (timeValid()) fetcher.saveAgenda(localNow().today);
    sealSavedState(st);
    memcpy(rtcState, static_cast<const void *>(&st), sizeof st);

    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    // A button still held from the wake would wake the board straight away.
    for (uint32_t t = millis(); digitalRead(BUTTON_1) == LOW && millis() - t < 5000;) delay(10);
    rtc_gpio_pullup_en((gpio_num_t)BUTTON_1);
    rtc_gpio_pulldown_dis((gpio_num_t)BUTTON_1);
    esp_sleep_enable_ext0_wakeup((gpio_num_t)BUTTON_1, 0);
    if (timer) {
        esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
        Serial.printf("[sleep] %lld s\n", (long long)seconds);
    } else {
        Serial.println("[sleep] until the button is pressed");
    }
    Serial.flush();
    esp_deep_sleep_start();
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(100);
    setenv("TZ", TIMEZONE, 1);
    tzset();

    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    const bool cold = esp_reset_reason() == ESP_RST_POWERON || !restoreState();
    if (cold) resetSavedState(st);
    // Anything but the timer (button, reset, power-on) fetches everything.
    const bool refreshAll = cold || cause != ESP_SLEEP_WAKEUP_TIMER;
    Serial.printf("\nHome dashboard (%s)\n", cold ? "cold start" : cause == ESP_SLEEP_WAKEUP_EXT0 ? "button" : "wake");
    fetcher.restoreAgenda();

    framebuffer = (uint8_t *)ps_calloc(1, EPD_WIDTH * EPD_HEIGHT / 2);
    if (!framebuffer) {
        Serial.println("framebuffer allocation failed");
        sleepNow(REFRESH_MINUTES * 60, true);
    }
    epd_init();
    pinMode(BUTTON_1, INPUT_PULLUP);
    sleepTouch(); // first, so no path leaves the touch chip awake

    if (esp_reset_reason() == ESP_RST_BROWNOUT) {
        // The cell couldn't carry the WiFi load: rest one interval without WiFi
        // instead of rebooting straight back into it.
        Serial.println("[batterij] brownout, skipping this update");
        sleepNow(REFRESH_MINUTES * 60, true);
    }

    pushReading(st.battery, readBatteryVolts());
    const BatteryView battery = batteryView(st.battery, st.shownBattery);
    Serial.printf("[batterij] %.2f V, %d%%, state %d\n", st.battery.volts[0], battery.percent, (int)battery.state);
    st.shownBattery = battery.state;
    if (battery.state == BatteryState::Empty) {
        showMessage("Batterij leeg", "Laad op en druk op SENSOP_VN");
        sleepNow(0, false);
    }

    if (cold) showMessage("Verbinden...", WIFI_SSID);

    if (!connectWifi() || !timeValid()) {
        const bool haveData = st.fresh.lastOkUtc[(int)Source::Prices] || st.fresh.lastOkUtc[(int)Source::Weather] ||
                              st.fresh.lastOkUtc[(int)Source::Waste];
        if (timeValid() && haveData) {
            redraw(localNow(), battery);
        } else {
            char detail[96];
            snprintf(detail, sizeof detail, "WiFi \"%s\" niet bereikbaar", WIFI_SSID);
            showMessage("Geen verbinding", detail);
        }
        sleepNow(sleepSeconds(time(nullptr), timeValid(), REFRESH_MINUTES), true);
    }

    LocalNow n = localNow();
    const int32_t today = daysFromCivil(n.today);
    const Due due = dueAt(st, n.utc, today, refreshAll);
    if (fetcher.wan(WiFi.isConnected())) st.fresh.lastOkUtc[(int)Source::Wan] = n.utc;
    if (due.waste) {
        bool complete = false;
        const bool ok = fetcher.waste(n.today, complete);
        markWaste(st, n.utc, today, ok, complete);
    }
    if (due.weather) markWeather(st, n.utc, fetcher.weather());
    if (due.prices) markPrices(st, n.utc, fetcher.prices(n.utc));

    n = localNow();
    redraw(n, battery);
    sleepNow(sleepSeconds(n.utc, true, REFRESH_MINUTES), true);
}

void loop() {} // never reached: setup() ends in deep sleep
