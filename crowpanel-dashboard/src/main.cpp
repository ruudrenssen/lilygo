// Home dashboard for the Elecrow CrowPanel ESP32 5.79" e-paper (792x272, b/w).
//
// Same information as the LilyGo home dashboard (../home-dashboard): waste
// pickups (RD4), the weather (Open-Meteo), the electricity price for the next
// 16 hours, and whether the two internet lines on the UniFi gateway are up.
//
// Runs on USB and stays awake. Every minute on the minute it checks the
// internet lines and redraws the screen without a flash (partial refresh); once
// an hour it does a full refresh to clear ghosting. Prices are fetched every
// quarter, the weather every hour, the waste calendar once a day (../shared).
// The MENU button refetches everything and does a full refresh.

#ifndef BOARD_HAS_PSRAM
#error "Build with the crowpanel env in platformio.ini (it sets up the octal PSRAM)."
#endif

#include <Arduino.h>
#include <GxEPD2_BW.h>
#include <SPI.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <time.h>

#include "config.h"
#include "fetch.h"
#include "home_model.h"
#include "schedule.h"
#include "sleep_state.h"
#include "tick.h"
#include "ui.h"

// TLS needs more than the default 8 KB loop stack.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {

using namespace home;

// Panel wiring on the CrowPanel 5.79". IO7 powers the panel: it must be HIGH
// before any SPI and stays HIGH, so the panel keeps its image for partial refreshes.
constexpr int kPanelPower = 7;
constexpr int kSck = 12, kMosi = 11, kCs = 45, kDc = 46, kRst = 47, kBusy = 48;

GxEPD2_BW<GxEPD2_579_GDEY0579T93, GxEPD2_579_GDEY0579T93::HEIGHT> display(
    GxEPD2_579_GDEY0579T93(kCs, kDc, kRst, kBusy));

SavedState st; // the last good data (in RAM: the board doesn't sleep)
const FetchConfig fetchConfig = {RD4_POSTCODE, RD4_HOUSE_NUMBER, RD4_HOUSE_EXT, WEATHER_LAT, WEATHER_LON,
                                 WEATHER_ICON_HOURS, UNIFI_HOST, UNIFI_API_KEY};
Fetcher fetcher(fetchConfig, st);
crow::TickState tick;
bool refetchAll = true;      // at start and after the button
bool messageShown = false;   // a message is on screen (no clock yet)

// ------------------------------------------------------------ time

bool timeValid() { return time(nullptr) > 1700000000; }

struct LocalNow {
    int64_t utc;
    Ymd today;
    int hour, minute;
    int32_t offset; // local - UTC, seconds
};

LocalNow localNow() {
    const time_t t = time(nullptr);
    LocalNow n;
    struct tm lt;
    localtime_r(&t, &lt);
    n.utc = t;
    n.today = {lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday};
    n.hour = lt.tm_hour;
    n.minute = lt.tm_min;
    const int64_t localSecs = (int64_t)daysFromCivil(n.today) * 86400 + lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec;
    n.offset = (int32_t)(localSecs - n.utc);
    return n;
}

int64_t nowMs() {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

// ------------------------------------------------------------ WiFi

// Started once in setup(): WiFi reconnects by itself, and SNTP sets the clock
// whenever the network is there (also when it comes up later, after a power cut).
void startWifi() {
    Serial.printf("[wifi] connecting to %s\n", WIFI_SSID);
    configTzTime(TIMEZONE, NTP_SERVER);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

// Waits up to timeoutMs for WiFi and the clock. Returns whether WiFi is up.
bool waitForWifi(uint32_t timeoutMs) {
    const uint32_t start = millis();
    while ((!WiFi.isConnected() || !timeValid()) && millis() - start < timeoutMs) delay(50);
    return WiFi.isConnected();
}

// ------------------------------------------------------------ screen

void showMessage(const char *title, const char *detail) {
    crow::renderMessage(display, title, detail);
    display.display(false);
    display.powerOff();
    messageShown = true;
}

void redraw(const LocalNow &n, crow::Refresh how) {
    crow::ScreenData d;
    d.today = n.today;
    d.hour = n.hour;
    d.minute = n.minute;
    d.utcOffsetSec = n.offset;
    d.agenda = &fetcher.agenda();
    d.weather = &st.weather;
    d.prices = &st.prices;
    d.nowUtc = n.utc;
    d.wan = st.wan;
    d.place = WEATHER_PLACE;
    d.wan1Name = WAN1_NAME;
    d.wan2Name = WAN2_NAME;
    display.setFullWindow();
    crow::renderHome(display, d);
    // Partial: no black flash. Full: clears what partial refreshes leave behind.
    display.display(how == crow::Refresh::Partial);
    display.powerOff(); // stops the panel's driving voltages; the image and its RAM stay
    messageShown = false;
}

// ------------------------------------------------------------ one minute

// Prices, weather and waste, when due. Runs after the redraw, so a slow or
// unreachable server never delays the minute; new data shows at the next one.
void fetchDue(const LocalNow &n) {
    const int32_t today = daysFromCivil(n.today);
    const Due due = dueAt(st, n.utc, today, refetchAll);
    refetchAll = false;
    bool waste = false, weather = false, prices = false;
    if (due.waste) {
        bool complete = false;
        const bool ok = fetcher.waste(n.today, complete);
        markWaste(st, n.utc, today, ok, complete);
        waste = true;
    }
    if (due.weather) {
        markWeather(st, n.utc, fetcher.weather());
        weather = true;
    }
    if (due.prices) {
        markPrices(st, n.utc, fetcher.prices(n.utc));
        prices = true;
    }
    if (waste || weather || prices)
        Serial.printf("[tick] fetched:%s%s%s\n", prices ? " prices" : "", weather ? " weather" : "",
                  waste ? " waste" : "");
}

void minute(bool button) {
    if (button) refetchAll = true;
    const bool online = waitForWifi(!timeValid() ? WIFI_TIMEOUT_MS : 0);
    if (!timeValid()) {
        // No clock yet (first start without WiFi): say so once, keep trying.
        if (!messageShown || button) {
            char detail[96];
            snprintf(detail, sizeof detail, "WiFi \"%s\" niet bereikbaar", WIFI_SSID);
            showMessage("Geen verbinding", detail);
        }
        return;
    }
    LocalNow n = localNow();
    // The internet lines first (a quick call to the gateway), so the badge is current.
    if (online) {
        if (fetcher.wan(WiFi.isConnected())) st.fresh.lastOkUtc[(int)Source::Wan] = n.utc;
    } else {
        Serial.println("[tick] no WiFi: showing the last data");
    }
    if (refetchAll && online) fetchDue(n); // start or button: everything first, then draw

    n = localNow();
    const int32_t localDayHour = daysFromCivil(n.today) * 24 + n.hour;
    const crow::Refresh how = crow::refreshAt(tick, n.utc, localDayHour, true, button);
    if (how != crow::Refresh::None) {
        redraw(n, how);
        Serial.printf("[tick] %02d:%02d %s refresh\n", n.hour, n.minute, how == crow::Refresh::Full ? "full" : "partial");
    }
    if (online && WiFi.isConnected()) fetchDue(localNow());
}

// MENU is caught by an interrupt, so a press during a fetch or a refresh isn't lost.
volatile bool menuPressed = false;
volatile uint32_t menuAtMs = 0;
void IRAM_ATTR onMenu() {
    const uint32_t now = millis();
    if (now - menuAtMs > 300) menuPressed = true; // debounce
    menuAtMs = now;
}

bool takeMenu() {
    if (!menuPressed) return false;
    menuPressed = false;
    Serial.println("[knop] MENU: refresh everything");
    return true;
}

// Waits until just after the next whole minute; returns true when MENU was pressed.
bool waitForNextMinute() {
    const uint32_t start = millis();
    const uint32_t wait = timeValid() ? crow::msToNextMinute(nowMs()) : 60000;
    while (millis() - start < wait) {
        if (menuPressed) return takeMenu();
        delay(20);
    }
    return takeMenu();
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println("\nHome dashboard (CrowPanel 5.79\")");
    setenv("TZ", TIMEZONE, 1);
    tzset();
    resetSavedState(st);

    pinMode(MENU_BUTTON, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(MENU_BUTTON), onMenu, FALLING);
    pinMode(kPanelPower, OUTPUT);
    digitalWrite(kPanelPower, HIGH);
    delay(10);
    SPI.begin(kSck, -1, kMosi, kCs);
    display.init(0, true, 2, false);
    display.setRotation(2); // upside down: the board hangs with its USB port on the other side (Rudy)

    showMessage("Verbinden...", WIFI_SSID);
    startWifi();
    minute(false);
}

void loop() { minute(waitForNextMinute()); }
