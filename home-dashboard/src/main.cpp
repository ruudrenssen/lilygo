// Home dashboard for the LilyGo T5 4.7" e-paper V2.3 and the T5 E-Paper S3 Pro
// (ESP32-S3). What differs between them is in board_t5_v23.cpp and board_t5_pro.cpp.
//
// Shows upcoming waste pickups (RD4), today's weather (Open-Meteo), the
// electricity price for the next 16 hours (dynamisch-tarief.nl), whether the
// two internet lines on the UniFi gateway are up, and the battery state.
//
// Runs on battery: every wake is one pass through setup(). It reads the battery,
// connects, fetches what's due, redraws the whole screen and goes back to deep
// sleep until one minute past the next quarter (REFRESH_MINUTES). Prices and the
// internet lines are fetched every wake, the weather hourly, the waste calendar
// once a day. The button (SENSOP_VN on the V2.3, BOOT on the Pro) wakes the board
// and fetches everything. The last good data is kept in RTC memory (see sleep_state.h).

#ifndef BOARD_HAS_PSRAM
#error "This firmware needs PSRAM (OPI). Build with the t5-s3 or t5-pro env in platformio.ini."
#endif

#include <Arduino.h>
#include <WiFi.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_sntp.h>
#include <string.h>
#include <time.h>

#include "battery.h"
#include "board.h"
#include "config.h"
#include "epd_driver.h"
#include "home_model.h"
#include "fetch.h"
#include "schedule.h"
#include "sleep_state.h"
#include "ui.h"

// TLS needs more stack than the default 8 KB loop task.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

// The saved state as raw bytes: RTC_NOINIT keeps it across deep sleep and is
// never initialised by the startup code (SavedState has constructors, so it
// can't live in RTC_DATA_ATTR itself). Checked with savedStateValid().
RTC_NOINIT_ATTR static uint32_t rtcState[(sizeof(home::SavedState) + 3) / 4];

#if POWER_METER
RTC_NOINIT_ATTR static power::Meter meter; // checked with power::restore()
#endif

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

// ------------------------------------------------------------ drawing

// Shows the framebuffer, with the battery measurement on top in the meter build.
void showScreen() {
#if POWER_METER
    const power::Text t = power::describe(meter);
    for (const char *line : t.line)
        if (*line) Serial.printf("[meter] %s\n", line);
    ui::drawNotes(framebuffer, t.line, power::kLines);
#endif
    board::show(framebuffer);
}

void showMessage(const char *title, const char *detail) {
    ui::renderMessage(framebuffer, title, detail);
    showScreen();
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
    showScreen();
    Serial.printf("[screen] redrawn at %s\n", d.updated);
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

#if POWER_METER
    const bool wifiOk = WiFi.isConnected();
#endif
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    board::beforeSleep();
    // A button still held from the wake would wake the board straight away.
    for (uint32_t t = millis(); digitalRead(board::kButton) == LOW && millis() - t < 5000;) delay(10);
#if POWER_METER
    // As late as possible, so that the whole wake is counted.
    power::onSleep(meter, board::readPower(), time(nullptr), timeValid(), millis(), wifiOk);
#endif
    rtc_gpio_pullup_en(board::kButton);
    rtc_gpio_pulldown_dis(board::kButton);
    esp_sleep_enable_ext0_wakeup(board::kButton, 0);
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
    board::begin();
#if POWER_METER
    power::restore(meter);
    power::onWake(meter, board::readPower(), time(nullptr));
#endif

    if (esp_reset_reason() == ESP_RST_BROWNOUT) {
        // The cell couldn't carry the WiFi load: rest one interval without WiFi
        // instead of rebooting straight back into it.
        Serial.println("[batterij] brownout, skipping this update");
        sleepNow(REFRESH_MINUTES * 60, true);
    }

    const BatteryView battery = board::readBattery(st.battery, st.shownBattery);
    Serial.printf("[batterij] %.2f V, %d%%, state %d\n", st.battery.volts[0], battery.percent, (int)battery.state);
    st.shownBattery = battery.state;
    if (battery.state == BatteryState::Empty) {
        showMessage("Batterij leeg", board::kEmptyHint);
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
