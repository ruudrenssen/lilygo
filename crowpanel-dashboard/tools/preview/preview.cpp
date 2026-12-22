// Renders the CrowPanel dashboard with made-up data to images, so layout
// changes can be checked without flashing the board. See build.sh.
// Also checks that each column stays inside its own edges: exits 1 if not.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <Adafruit_GFX.h>

#include "home_model.h"
#include "ui.h"

using namespace home;

static int failures = 0;

static void save(GFXcanvas1 &c, const char *dir, const char *name) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s.pbm", dir, name);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P4\n%d %d\n", c.width(), c.height());
    const int bytesPerRow = (c.width() + 7) / 8;
    const uint8_t *buf = c.getBuffer();
    for (int i = 0; i < bytesPerRow * c.height(); i++) fputc((uint8_t)~buf[i], f); // PBM: 1 = black
    fclose(f);
    printf("wrote %s\n", path);
}

// Renders each column alone and fails when a black pixel lands outside it.
static void checkColumn(void (*draw)(Adafruit_GFX &, const crow::ScreenData &), const crow::ScreenData &d,
                        int x0, int x1, const char *scenario, const char *column) {
    GFXcanvas1 c(crow::kWidth, crow::kHeight);
    c.fillScreen(0xFFFF);
    draw(c, d);
    for (int y = 0; y < crow::kHeight; y++)
        for (int x = 0; x < crow::kWidth; x++)
            if (!c.getPixel(x, y) && (x < x0 || x >= x1)) {
                printf("BOUNDS %s: %s column draws at x=%d y=%d (allowed %d..%d)\n", scenario, column, x, y, x0, x1 - 1);
                failures++;
                return;
            }
}

static Agenda agenda;
static Weather weather;
static PriceSeries prices;

static void add(Ymd d, const char *label) {
    Event &e = agenda.events[agenda.count++];
    e.day = d;
    snprintf(e.label, sizeof e.label, "%s", label);
}

static void makePrices(int64_t startUtc, size_t n, float offset = 0) {
    prices = PriceSeries();
    for (size_t k = 0; k < n; k++) {
        PricePoint &p = prices.points[prices.count++];
        p.fromUtc = startUtc + (int64_t)k * 900;
        p.tillUtc = p.fromUtc + 900;
        p.price = offset + 0.22f + 0.08f * sinf(k / 7.0f) + ((k >= 36 && k < 40) ? 0.06f : 0);
        p.valid = true;
    }
}

static int64_t iso(const char *s) {
    int64_t t = 0;
    parseIsoUtc(s, t);
    return t;
}

static crow::ScreenData base(const char *nowIso, Ymd today, int hour, int minute) {
    crow::ScreenData d;
    d.today = today;
    d.hour = hour;
    d.minute = minute;
    d.utcOffsetSec = 3600;
    d.agenda = &agenda;
    d.weather = &weather;
    d.prices = &prices;
    d.nowUtc = iso(nowIso);
    d.wan.reachable = true;
    d.wan.wan1 = d.wan.wan2 = LineState::Up;
    return d;
}

static void render(const crow::ScreenData &d, const char *dir, const char *name) {
    GFXcanvas1 c(crow::kWidth, crow::kHeight);
    crow::renderHome(c, d);
    save(c, dir, name);
    checkColumn(crow::detail::drawAgenda, d, crow::kDeadLeft, crow::kAgendaRight, name, "agenda");
    checkColumn(crow::detail::drawMiddle, d, crow::kMiddleLeft, crow::kMiddleRight, name, "middle");
    checkColumn(crow::detail::drawPrices, d, crow::kPricesLeft, crow::kWidth, name, "prices");
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";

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

    // Saturday 12 Dec, 10:05: GFT today, boxed.
    makePrices(iso("2026-12-12T10:00:00+01:00"), kMaxPrices);
    crow::ScreenData d = base("2026-12-12T10:05:00+01:00", {2026, 12, 12}, 10, 5);
    render(d, dir, "normal");

    d.wan.wan2 = LineState::Down;
    render(d, dir, "kpn-offline");
    d.wan.wan2 = LineState::Up;
    d.wan.wan1 = LineState::Down;
    render(d, dir, "odido-offline");
    d.wan.wan2 = LineState::Down;
    render(d, dir, "geen-internet");
    d = base("2026-12-12T10:05:00+01:00", {2026, 12, 12}, 10, 5);
    d.wan.reachable = false;
    render(d, dir, "router-onbereikbaar");

    // Wednesday 16 Dec: two pickups on one day, plus three on the 30th.
    makePrices(iso("2026-12-15T19:00:00+01:00"), kMaxPrices);
    d = base("2026-12-15T19:05:00+01:00", {2026, 12, 15}, 19, 5);
    render(d, dir, "evening-before-pickup");
    d = base("2026-12-28T09:05:00+01:00", {2026, 12, 28}, 9, 5);
    makePrices(iso("2026-12-28T09:00:00+01:00"), kMaxPrices);
    render(d, dir, "two-pickups");

    makePrices(iso("2026-12-12T10:00:00+01:00"), 20);
    d = base("2026-12-12T10:05:00+01:00", {2026, 12, 12}, 14, 5);
    render(d, dir, "short-prices");

    {
        PriceSeries ez;
        const int64_t q = iso("2026-12-12T10:00:00+01:00");
        for (int h = 0; h <= kPriceHours; h++) {
            PricePoint &p = ez.points[ez.count++];
            p.fromUtc = q - q % 3600 + h * 3600;
            p.tillUtc = p.fromUtc + 3600;
            p.price = 0.25f + 0.03f * (h % 4);
            p.valid = true;
        }
        fillPriceGap(prices, ez, d.nowUtc);
    }
    render(d, dir, "energyzero-fallback");

    makePrices(iso("2026-12-12T10:00:00+01:00"), kMaxPrices, -0.25f);
    render(d, dir, "negative-prices");

    prices = PriceSeries();
    render(d, dir, "no-prices");

    makePrices(iso("2026-12-12T10:00:00+01:00"), kMaxPrices);
    weather.now = -12.4f;
    weather.min = -15.2f;
    weather.max = -8.0f;
    weather.icon = WeatherIcon::Sneeuw;
    render(d, dir, "frost");
    weather.now = 18.0f;
    weather.min = 11.0f;
    weather.max = 21.0f;
    weather.icon = WeatherIcon::Zon;
    render(d, dir, "sun");
    weather.icon = WeatherIcon::Onweer;
    render(d, dir, "onweer");
    weather.valid = false;
    render(d, dir, "no-weather");
    weather.valid = true;

    const size_t saved = agenda.count;
    agenda.count = 0;
    render(d, dir, "empty-agenda");
    agenda.count = saved;

    GFXcanvas1 c(crow::kWidth, crow::kHeight);
    crow::renderMessage(c, "Verbinden...", "Cherry");
    save(c, dir, "message-connecting");
    crow::renderMessage(c, "Geen verbinding", "WiFi \"Cherry\" niet bereikbaar");
    save(c, dir, "message-no-wifi");

    if (failures) printf("%d bounds failures\n", failures);
    return failures ? 1 : 0;
}
