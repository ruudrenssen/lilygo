// Renders the home dashboard with made-up data to images, so layout changes
// can be checked without flashing the board. See tools/preview/build.sh.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "epd_driver.h"
#include "battery.h"
#include "home_model.h"
#include "ui.h"

using namespace home;

static void save(const std::vector<uint8_t> &fb, const char *dir, const char *name) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s.pgm", dir, name);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P5\n%d %d\n255\n", EPD_WIDTH, EPD_HEIGHT);
    for (int y = 0; y < EPD_HEIGHT; y++)
        for (int x = 0; x < EPD_WIDTH; x++) {
            uint8_t b = fb[y * EPD_WIDTH / 2 + x / 2];
            uint8_t v = (x % 2) ? (b >> 4) : (b & 0x0F);
            fputc(v * 17, f);
        }
    fclose(f);
    printf("wrote %s\n", path);
}

static Agenda agenda;
static Weather weather;
static PriceSeries prices;

static void add(Ymd d, const char *label) {
    Event &e = agenda.events[agenda.count++];
    e.day = d;
    snprintf(e.label, sizeof e.label, "%s", label);
}

static void makePrices(int64_t startUtc, size_t n) {
    prices.count = 0;
    for (size_t k = 0; k < n; k++) {
        PricePoint &p = prices.points[prices.count++];
        p.fromUtc = startUtc + (int64_t)k * 900;
        p.tillUtc = p.fromUtc + 900;
        p.price = 0.22f + 0.08f * sinf(k / 7.0f) + ((k >= 36 && k < 40) ? 0.06f : 0);
        p.valid = true;
    }
}

static ui::ScreenData base(int64_t now) {
    ui::ScreenData d;
    d.today = {2026, 12, 12};
    d.hour = 10;
    d.utcOffsetSec = 3600;
    snprintf(d.updated, sizeof d.updated, "10:00");
    d.agenda = &agenda;
    d.weather = &weather;
    d.prices = &prices;
    d.nowUtc = now;
    d.wan.reachable = true;
    d.wan.wan1 = d.wan.wan2 = LineState::Up;
    for (size_t s = 0; s < kSourceCount; s++) d.fresh.lastOkUtc[s] = now - 60;
    return d;
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    std::vector<uint8_t> fb(EPD_WIDTH * EPD_HEIGHT / 2);

    add({2026, 12, 12}, "GFT");
    add({2026, 12, 16}, "Restafval");
    add({2026, 12, 16}, "PMD");
    add({2026, 12, 18}, "Papier");
    add({2026, 12, 23}, "GFT");
    add({2026, 12, 30}, "Restafval");
    add({2026, 12, 30}, "PMD");
    add({2026, 12, 30}, "Kerstbomen");
    weather.valid = true;
    weather.now = 6.2f;
    weather.min = 3.9f;
    weather.max = 8.1f;
    weather.icon = WeatherIcon::Regen;

    int64_t now;
    parseIsoUtc("2026-12-12T10:05:00+01:00", now);
    int64_t quarter;
    parseIsoUtc("2026-12-12T10:00:00+01:00", quarter);
    makePrices(quarter, kMaxPrices);

    ui::ScreenData d = base(now);
    ui::renderHome(fb.data(), d);
    save(fb, dir, "normal");

    d.wan.wan2 = LineState::Down;
    ui::renderHome(fb.data(), d);
    save(fb, dir, "kpn-offline");

    d = base(now);
    d.wan.wan1 = LineState::Down;
    ui::renderHome(fb.data(), d);
    save(fb, dir, "odido-offline");

    d.wan.wan2 = LineState::Down;
    ui::renderHome(fb.data(), d);
    save(fb, dir, "geen-internet");

    d = base(now);
    d.wan.reachable = false;
    d.fresh.lastOkUtc[(int)Source::Wan] = 0;
    ui::renderHome(fb.data(), d);
    save(fb, dir, "router-onbereikbaar");

    makePrices(quarter, 20);
    d = base(now);
    ui::renderHome(fb.data(), d);
    save(fb, dir, "short-prices");

    // Main source stops after 20 quarters; EnergyZero hours fill the rest.
    {
        PriceSeries ez;
        for (int h = 0; h <= kPriceHours; h++) {
            PricePoint &p = ez.points[ez.count++];
            p.fromUtc = quarter - quarter % 3600 + h * 3600;
            p.tillUtc = p.fromUtc + 3600;
            p.price = 0.25f + 0.03f * (h % 4);
            p.valid = true;
        }
        fillPriceGap(prices, ez, now);
    }
    d = base(now);
    ui::renderHome(fb.data(), d);
    save(fb, dir, "energyzero-fallback");
    prices.fallback = false;

    prices.count = 0;
    d = base(now);
    d.fresh.lastOkUtc[(int)Source::Prices] = now - 3 * 3600;
    ui::renderHome(fb.data(), d);
    save(fb, dir, "no-prices");
    makePrices(quarter, kMaxPrices);

    size_t saved = agenda.count;
    agenda.count = 0;
    d = base(now);
    ui::renderHome(fb.data(), d);
    save(fb, dir, "empty-agenda");
    agenda.count = saved;

    int64_t evening;
    parseIsoUtc("2026-12-12T19:05:00+01:00", evening);
    parseIsoUtc("2026-12-12T19:00:00+01:00", quarter);
    makePrices(quarter, kMaxPrices);
    d = base(evening);
    d.hour = 19;
    snprintf(d.updated, sizeof d.updated, "19:05");
    weather.icon = WeatherIcon::HalfBewolkt;
    weather.now = -2.4f;
    ui::renderHome(fb.data(), d);
    save(fb, dir, "evening");

    // 14:00 on a pickup day: today's pickup is still listed, without the box.
    int64_t afternoon;
    parseIsoUtc("2026-12-12T14:05:00+01:00", afternoon);
    parseIsoUtc("2026-12-12T14:00:00+01:00", quarter);
    makePrices(quarter, kMaxPrices);
    d = base(afternoon);
    d.hour = 14;
    snprintf(d.updated, sizeof d.updated, "14:05");
    ui::renderHome(fb.data(), d);
    save(fb, dir, "afternoon");

    // 19:00 the evening before a pickup: tomorrow's pickup is boxed.
    int64_t eveBefore;
    parseIsoUtc("2026-12-15T19:05:00+01:00", eveBefore);
    parseIsoUtc("2026-12-15T19:00:00+01:00", quarter);
    makePrices(quarter, kMaxPrices);
    d = base(eveBefore);
    d.today = {2026, 12, 15};
    d.hour = 19;
    snprintf(d.updated, sizeof d.updated, "19:05");
    ui::renderHome(fb.data(), d);
    save(fb, dir, "evening-before-pickup");

    d.fresh.lastOkUtc[(int)Source::Weather] = evening - 5 * 3600;
    d.wifiOk = false;
    weather.icon = WeatherIcon::Onweer;
    ui::renderHome(fb.data(), d);
    save(fb, dir, "stale-weather");

    const WeatherIcon icons[] = {WeatherIcon::Zon, WeatherIcon::Bewolkt, WeatherIcon::Mist, WeatherIcon::Sneeuw};
    const char *names[] = {"icon-zon", "icon-bewolkt", "icon-mist", "icon-sneeuw"};
    for (int i = 0; i < 4; i++) {
        weather.icon = icons[i];
        d = base(evening);
        ui::renderHome(fb.data(), d);
        save(fb, dir, names[i]);
    }

    d = base(evening);
    d.wifiOk = false;
    for (size_t s = 0; s < kSourceCount; s++) d.fresh.lastOkUtc[s] = 0;
    d.wan.reachable = false;
    ui::renderHome(fb.data(), d);
    save(fb, dir, "nothing-fetched");

    ui::renderMessage(fb.data(), "Verbinden...", "WiFi");
    save(fb, dir, "message");

    // Battery icon, top right.
    struct {
        BatteryState state;
        int percent;
        const char *name;
    } batteries[] = {{BatteryState::Level, 60, "battery-level-60"},
                     {BatteryState::Charging, 40, "battery-charging-40"},
                     {BatteryState::Full, 100, "battery-full"},
                     {BatteryState::Low, 2, "battery-low"}};
    parseIsoUtc("2026-12-12T10:00:00+01:00", quarter);
    makePrices(quarter, kMaxPrices);
    weather.icon = WeatherIcon::Regen;
    weather.now = 6.2f;
    for (auto &b : batteries) {
        d = base(now);
        d.battery = {b.state, b.percent};
        ui::renderHome(fb.data(), d);
        save(fb, dir, b.name);
    }
    d = base(now);
    d.wan.wan1 = LineState::Down;
    d.battery = {BatteryState::Level, 60};
    ui::renderHome(fb.data(), d);
    save(fb, dir, "battery-odido-offline");

    ui::renderMessage(fb.data(), "Batterij leeg", "Laad op en druk op SENSOP_VN");
    save(fb, dir, "battery-empty");
    return 0;
}
