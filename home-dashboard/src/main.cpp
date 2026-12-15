// Home dashboard for the LilyGo T5 4.7" e-paper (ESP32-S3).
//
// Shows upcoming waste pickups (RD4), today's weather (Open-Meteo), the
// electricity price for the next 12 hours (dynamisch-tarief.nl) and whether
// the two internet lines on the UniFi gateway are up.
//
// Each part of the screen is redrawn on its own schedule:
//   prices (+ footer)  every REFRESH_MINUTES, on the quarter
//   weather            every hour
//   waste agenda       fetched at 0:00; also redrawn at 18:00 (switch to tomorrow)
//   date               at 0:00, together with a full refresh that clears ghosting
//   internet badge     polled every WAN_POLL_SECONDS, redrawn only on a change
// Tap the screen or press the button next to the USB port (IO21) to refetch
// everything and redraw the whole screen.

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
#include "home_model.h"
#include "http_fetch.h"
#include "ui.h"
#include "utilities.h"

// TLS needs more stack than the default 8 KB loop task.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {

using namespace home;

uint8_t *framebuffer = nullptr;
TouchDrvGT911 touch;
bool touchOk = false;

// Two agendas so a failed or partial RD4 fetch never wipes the shown one.
Agenda agendaA, agendaB;
Agenda *agenda = &agendaA;
Weather weather;
PriceSeries prices;
WanStatus wan;
Freshness fresh;

int wanFailures = 0;           // consecutive failed gateway polls
Badge shownBadge = Badge::None;
int32_t shownDay = -1;         // daysFromCivil of the date on the panel
bool shownEvening = false;     // the agenda on the panel uses the 18:00 switch
bool homeShown = false;     // the dashboard (not a message) is on the panel
bool messageShown = false;
uint8_t *areaBuf = nullptr;    // scratch for partial updates

bool wasteDue = true;          // fetch the calendar (at 0:00, retried until it works)
int64_t nextWasteUtc = 0, nextWeatherUtc = 0, nextPricesUtc = 0;
uint32_t nextWanMs = 0, nextTouchPollMs = 0;
bool refreshAll = true;

constexpr int64_t kRetrySeconds = 10 * 60;

// ------------------------------------------------------------ time

bool timeValid() { return time(nullptr) > 1700000000; }

struct LocalNow {
    int64_t utc;
    Ymd today;
    int hour, minute;
    int32_t offset; // local - UTC, seconds
};

LocalNow localNow() {
    LocalNow n;
    time_t t = time(nullptr);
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

// Start of the next local hour.
int64_t nextHour(const LocalNow &n) { return n.utc + (60 - n.minute) * 60 - (n.utc % 60); }

// One minute past the next quarter-hour boundary (prices change on the quarter).
int64_t nextQuarter(int64_t utc) {
    const int64_t period = REFRESH_MINUTES * 60;
    return ((utc - 60) / period + 1) * period + 60;
}

// ------------------------------------------------------------ fetching

// Non-blocking WiFi: starts the connection once and lets the core reconnect.
// If it stays down, it gives the connection a fresh start every minute.
uint32_t nextWifiKickMs = 0;
bool wifiStarted = false, clockStarted = false;

bool wifiReady() {
    if (WiFi.isConnected()) {
        if (!clockStarted) {
            Serial.printf("[wifi] connected, IP %s, RSSI %d\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
            configTzTime(TIMEZONE, NTP_SERVER);
            clockStarted = true;
        }
        return true;
    }
    if (!wifiStarted) {
        Serial.printf("[wifi] connecting to %s\n", WIFI_SSID);
        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(true);
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        wifiStarted = true;
        nextWifiKickMs = millis() + 60000;
    } else if ((int32_t)(millis() - nextWifiKickMs) >= 0) {
        Serial.println("[wifi] still not connected, retrying");
        WiFi.disconnect();
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        nextWifiKickMs = millis() + 60000;
    }
    return false;
}

// Returns true when this year's calendar was fetched. `complete` is false when
// next year's part failed (then the pickups already known for it are kept).
bool fetchWaste(const LocalNow &n, bool &complete) {
    complete = true;
    char postcode[16];
    snprintf(postcode, sizeof postcode, "%s", RD4_POSTCODE);
    for (char *p = postcode; *p; p++)
        if (*p == ' ') *p = '+';

    JsonDocument filter;
    filter["success"] = true;
    filter["data"]["items"][0][0]["type"] = true;
    filter["data"]["items"][0][0]["date"] = true;

    Agenda *next = agenda == &agendaA ? &agendaB : &agendaA;
    next->clear();
    // From December on, January's pickups are in next year's calendar.
    const int years = n.today.m == 12 ? 2 : 1;
    for (int i = 0; i < years; i++) {
        char url[256];
        snprintf(url, sizeof url,
                 "https://data.rd4.nl/api/v1/waste-calendar?postal_code=%s&house_number=%s"
                 "&house_number_extension=%s&year=%d",
                 postcode, RD4_HOUSE_NUMBER, RD4_HOUSE_EXT, n.today.y + i);
        JsonDocument doc;
        char err[64];
        bool ok = httpGetJson(url, nullptr, doc, &filter, err, sizeof err);
        if (!ok) Serial.printf("[afval] %d failed: %s\n", n.today.y + i, err);
        else if (!(ok = parseRd4(doc.as<JsonVariantConst>(), *next)))
            Serial.printf("[afval] %d: no calendar in response\n", n.today.y + i);
        if (!ok) {
            if (i == 0) return false;
            // Next year's calendar may not be published yet, or this was a hiccup:
            // keep what we already knew about it, and try again later.
            carryOverYear(*agenda, *next, n.today.y + i);
            complete = false;
        }
    }
    agenda = next;
    Serial.printf("[afval] ok: %u pickups\n", (unsigned)agenda->count);
    return true;
}

// Today's min/max (daily[0]); the icon from the next WEATHER_ICON_HOURS hours.
// forecast_hours starts with the hour already under way, so ask for one more to
// still cover a full 4 hours ahead; forecast_days=2 lets them run past midnight.
bool fetchWeather() {
    char url[320];
    snprintf(url, sizeof url,
             "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
             "&current=temperature_2m,weather_code"
             "&hourly=weather_code&forecast_hours=%d"
             "&daily=weather_code,temperature_2m_max,temperature_2m_min"
             "&timezone=Europe%%2FAmsterdam&forecast_days=2",
             (double)WEATHER_LAT, (double)WEATHER_LON, WEATHER_ICON_HOURS + 1);
    JsonDocument doc;
    char err[64];
    Weather w;
    if (!httpGetJson(url, nullptr, doc, nullptr, err, sizeof err)) {
        Serial.printf("[weer] failed: %s\n", err);
        return false;
    }
    if (!parseWeather(doc.as<JsonVariantConst>(), w)) {
        Serial.println("[weer] failed: unexpected response");
        return false;
    }
    weather = w;
    Serial.printf("[weer] ok: %.1f C\n", weather.now);
    return true;
}

PriceCosts priceCosts; // learned from dynamisch-tarief, used for EnergyZero

// EnergyZero hourly market prices, from the hour under way, for the fallback.
bool fetchEnergyZero(int64_t nowUtc, PriceSeries &ez) {
    time_t from = (time_t)(nowUtc - nowUtc % 3600), till = from + 13 * 3600;
    struct tm a, b;
    gmtime_r(&from, &a);
    gmtime_r(&till, &b);
    char url[256];
    snprintf(url, sizeof url,
             "https://api.energyzero.nl/v1/energyprices?fromDate=%04d-%02d-%02dT%02d:00:00.000Z"
             "&tillDate=%04d-%02d-%02dT%02d:00:00.000Z&interval=4&usageType=1&inclBtw=false",
             a.tm_year + 1900, a.tm_mon + 1, a.tm_mday, a.tm_hour, b.tm_year + 1900, b.tm_mon + 1, b.tm_mday,
             b.tm_hour);
    JsonDocument doc;
    char err[64];
    if (!httpGetJson(url, nullptr, doc, nullptr, err, sizeof err)) {
        Serial.printf("[prijzen] EnergyZero failed: %s\n", err);
        return false;
    }
    return parseEnergyZero(doc.as<JsonVariantConst>(), priceCosts, ez);
}

// dynamisch-tarief.nl first; whatever it lacks of the next 12 hours comes from
// EnergyZero. It is asked again every quarter, so its own prices replace the
// fallback as soon as it has them.
bool fetchPrices(int64_t nowUtc) {
    PriceSeries p;
    {
        JsonDocument doc;
        char err[64];
        if (!httpGetJson("https://www.dynamisch-tarief.nl/api/stroom/kwartierprijzen?uren=12", nullptr, doc, nullptr,
                         err, sizeof err)) {
            Serial.printf("[prijzen] failed: %s\n", err);
        } else if (!parsePrices(doc.as<JsonVariantConst>(), p)) {
            Serial.println("[prijzen] failed: unexpected response");
        } else {
            learnCosts(doc.as<JsonVariantConst>(), priceCosts);
        }
    }
    size_t own = p.count;
    if (own < kMaxPrices) {
        PriceSeries ez;
        if (fetchEnergyZero(nowUtc, ez)) fillPriceGap(p, ez, nowUtc);
    }
    if (p.count == 0) return false;
    prices = p;
    Serial.printf("[prijzen] ok: %u intervals, %u from EnergyZero\n", (unsigned)own,
                  (unsigned)(prices.count - own));
    return true;
}

bool fetchWan() {
    char url[128];
    snprintf(url, sizeof url, "https://%s/proxy/network/api/s/default/stat/health", UNIFI_HOST);
    JsonDocument filter;
    filter["data"][0]["subsystem"] = true;
    filter["data"][0]["uptime_stats"]["WAN"]["alerting_monitors"][0]["health"] = true;
    filter["data"][0]["uptime_stats"]["WAN2"]["alerting_monitors"][0]["health"] = true;
    JsonDocument doc;
    char err[64] = "";
    WanStatus w;
    bool ok = httpGetJson(url, UNIFI_API_KEY, doc, &filter, err, sizeof err) &&
              parseWanHealth(doc.as<JsonVariantConst>(), w);
    if (!ok) {
        if (!err[0]) snprintf(err, sizeof err, "no wan data in response");
        // One missed poll is not worth a screen flash; two in a row is. A drop of
        // the board's own WiFi says nothing about the router, so it doesn't count.
        if (WiFi.isConnected() && ++wanFailures >= 2) wan.reachable = false;
        Serial.printf("[router] failed (%d in a row): %s\n", wanFailures, err);
        return false;
    }
    wanFailures = 0;
    wan = w;
    return true;
}

// ------------------------------------------------------------ drawing

void push() {
    epd_poweron();
    epd_clear();
    epd_draw_grayscale_image(epd_full_screen(), framebuffer);
    epd_poweroff();
}

// Pushes one region of the framebuffer to the panel; the rest stays as it is.
void pushArea(const ui::Box &b) {
    const int rowBytes = b.w / 2;
    for (int y = 0; y < b.h; y++)
        memcpy(areaBuf + y * rowBytes, framebuffer + ((b.y + y) * EPD_WIDTH + b.x) / 2, rowBytes);
    Rect_t r = {b.x, b.y, b.w, b.h};
    epd_clear_area(r);
    epd_draw_grayscale_image(r, areaBuf);
}

void showMessage(const char *title, const char *detail) {
    ui::renderMessage(framebuffer, title, detail);
    push();
}

// Draws the dashboard into the framebuffer and pushes `regions` to the panel,
// or the whole screen when `regions` is 0.
void redraw(const LocalNow &n, uint8_t regions = 0) {
    ui::ScreenData d;
    d.today = n.today;
    d.hour = n.hour;
    d.utcOffsetSec = n.offset;
    snprintf(d.updated, sizeof d.updated, "%02d:%02d", n.hour, n.minute);
    d.agenda = agenda;
    d.weather = &weather;
    d.prices = &prices;
    d.nowUtc = n.utc;
    d.wan = wan;
    d.fresh = fresh;
    d.wifiOk = WiFi.isConnected();
    d.place = WEATHER_PLACE;
    d.wan1Name = WAN1_NAME;
    d.wan2Name = WAN2_NAME;
    ui::renderHome(framebuffer, d);
    if (regions == 0 || !homeShown) {
        push();
        shownDay = daysFromCivil(n.today);
        shownEvening = n.hour >= 18;
        Serial.printf("[screen] full redraw at %s\n", d.updated);
    } else {
        epd_poweron();
        for (uint8_t i = 0; i < ui::kRegionCount; i++)
            if (regions & (1 << i)) pushArea(ui::regionBox((ui::Region)(1 << i)));
        epd_poweroff();
        Serial.printf("[screen] regions 0x%02x redrawn at %s\n", regions, d.updated);
    }
    if (regions == 0 || (regions & ui::kRegionAgenda)) shownEvening = n.hour >= 18;
    shownBadge = badgeFor(wan);
    homeShown = true;
}

// ------------------------------------------------------------ input

void setupTouch() {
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

void pollInput() {
    uint32_t now = millis();
    if ((int32_t)(now - nextTouchPollMs) < 0) return;
    // Polling the GT911 too often upsets it (LilyGo-EPD47 issue #143).
    nextTouchPollMs = now + 300;
    if (digitalRead(BUTTON_1) == LOW) {
        refreshAll = true;
        nextTouchPollMs = now + 1000;
        return;
    }
    int16_t x, y;
    if (touchOk && touch.getPoint(&x, &y, 1)) {
        Serial.printf("[touch] tap at %d,%d\n", x, y);
        refreshAll = true;
        nextTouchPollMs = millis() + 800;
    }
}

} // namespace

void setup() {
    Serial.begin(115200);
    delay(300);
    Serial.println("\nHome dashboard");

    framebuffer = (uint8_t *)ps_calloc(1, EPD_WIDTH * EPD_HEIGHT / 2);
    areaBuf = (uint8_t *)ps_calloc(1, EPD_WIDTH * EPD_HEIGHT / 2);
    if (!framebuffer || !areaBuf) {
        Serial.println("framebuffer allocation failed");
        while (true) delay(1000);
    }
    epd_init();
    pinMode(BUTTON_1, INPUT_PULLUP);
    setupTouch();
    showMessage("Verbinden...", WIFI_SSID);
}

void loop() {
    pollInput();
    delay(20);

    if (!wifiReady()) {
        if (homeShown && timeValid()) {
            // Keep the regular updates going, so the footer says WiFi is gone.
            LocalNow n = localNow();
            if (daysFromCivil(n.today) != shownDay) {
                redraw(n);
            } else if (n.utc >= nextPricesUtc) {
                nextPricesUtc = nextQuarter(n.utc);
                redraw(n, ui::kRegionPrices | ui::kRegionFooter);
            }
        } else if (!homeShown && !messageShown && millis() > 30000) {
            char detail[96];
            snprintf(detail, sizeof detail, "WiFi \"%s\" niet bereikbaar", WIFI_SSID);
            showMessage("Geen verbinding", detail);
            messageShown = true;
        }
        return;
    }
    if (!timeValid()) {
        static uint32_t nextLogMs = 0;
        if ((int32_t)(millis() - nextLogMs) >= 0) {
            Serial.println("[time] waiting for NTP");
            nextLogMs = millis() + 5000;
        }
        return;
    }

    LocalNow n = localNow();
    bool full = false;
    uint8_t regions = 0;

    if (refreshAll) {
        refreshAll = false;
        wasteDue = true;
        nextWasteUtc = nextWeatherUtc = nextPricesUtc = 0;
        nextWanMs = millis();
        full = true;
    }
    if (homeShown && daysFromCivil(n.today) != shownDay) {
        // Midnight: new date, new calendar, and one full refresh against ghosting.
        wasteDue = true;
        nextWasteUtc = 0;
        full = true;
    }
    if ((int32_t)(millis() - nextWanMs) >= 0) {
        nextWanMs = millis() + WAN_POLL_SECONDS * 1000UL;
        if (fetchWan()) fresh.lastOkUtc[(int)Source::Wan] = n.utc;
        if (badgeFor(wan) != shownBadge) regions |= ui::kRegionBadge;
    }
    if (wasteDue && n.utc >= nextWasteUtc) {
        bool complete = false;
        bool ok = fetchWaste(n, complete);
        if (ok) fresh.lastOkUtc[(int)Source::Waste] = n.utc;
        wasteDue = !(ok && complete);
        nextWasteUtc = n.utc + kRetrySeconds;
        if (ok) regions |= ui::kRegionAgenda | ui::kRegionFooter;
    }
    if (n.utc >= nextWeatherUtc) {
        bool ok = fetchWeather();
        if (ok) fresh.lastOkUtc[(int)Source::Weather] = n.utc;
        nextWeatherUtc = ok ? nextHour(n) : n.utc + kRetrySeconds;
        regions |= ok ? ui::kRegionWeather | ui::kRegionFooter : ui::kRegionFooter;
    }
    if (n.utc >= nextPricesUtc) {
        if (fetchPrices(n.utc)) fresh.lastOkUtc[(int)Source::Prices] = n.utc;
        nextPricesUtc = nextQuarter(n.utc);
        // The regular update, also when the fetch failed (the footer shows the age).
        regions |= ui::kRegionPrices | ui::kRegionFooter;
    }
    if (homeShown && (n.hour >= 18) != shownEvening) regions |= ui::kRegionAgenda; // 18:00 switch

    if (full) redraw(localNow());
    else if (regions) redraw(localNow(), regions);
}
