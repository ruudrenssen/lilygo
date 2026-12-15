#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "epd_driver.h"
#include "fonts/cond11.h"
#include "fonts/cond15b.h"
#include "fonts/cond17b.h"
#include "fonts/cond22b.h"
#include "fonts/cond9.h"
#include "fonts/digits52.h"
#include "fonts/digits78.h"
#include "fonts/text16.h"
#include "fonts/text16b.h"
#include "fonts/text28.h"
#include "fonts/text6.h"
#include "weather_icons.h"

namespace ui {

namespace {

using namespace home;

// 4-bit gray levels: 0 = black, 15 = white.
constexpr uint8_t kBlack = 0, kDark = 5, kMid = 9, kWhite = 15;

inline uint8_t c8(uint8_t level4) { return (uint8_t)(level4 * 17); }

// Roboto Condensed for the dashboard, Roboto for messages and the badge.
const GFXfont *const kStatus = &Text6;       // "bijgewerkt: 01:46"
const GFXfont *const kHours = &Cond9;        // chart hours, "nog niet bekend"
const GFXfont *const kLabel = &Cond11;       // agenda days, min/max, price range
const GFXfont *const kPlace = &Cond15b;      // "Kerkrade"
const GFXfont *const kItem = &Cond17b;       // agenda items
const GFXfont *const kMedium = &Cond17b;     // month, "Energieprijzen niet beschikbaar"
const GFXfont *const kNow = &Cond22b;        // current price
const GFXfont *const kTemp = &Digits52;      // digits, '-', ' ' and the degree sign only
const GFXfont *const kDay = &Digits78;       // same
const GFXfont *const kBody = &Text16;
const GFXfont *const kBodyBold = &Text16b;
const GFXfont *const kLarge = &Text28;

// Layout, measured from Rudy's design (Dec 2026), in panel pixels.
// Left column: agenda, one day per 100 px row; today's row is a black box.
constexpr int kAgendaX = 17, kAgendaRight = 233, kAgendaFirstHeading = 42, kAgendaPitch = 100;
constexpr int kAgendaItemOffset = 38, kAgendaDividerOffset = 57, kAgendaRows = 5;
// Date, centred.
constexpr int kDateCx = 434, kDayBaseline = 201, kMonthBaseline = 257;
// Weather.
constexpr int kWeatherCx = 773, kWeatherCy = 115;
constexpr int kPlaceX = 640, kPlaceBaseline = 257, kMinBaseline = 295, kMaxBaseline = 332, kMinMaxRight = 747;
constexpr int kTempRight = 926, kTempBaseline = 328;
// Price chart: one 11 px slot per quarter, 12 hours.
constexpr int kChartX = 249, kChartTop = 400, kChartBottom = 500, kSlot = 11, kBarW = 6;
constexpr int kChartW = kSlot * (int)kMaxPrices;
constexpr int kMaxLineRight = 935, kHourBaseline = 529;
constexpr int kPriceX = 796, kNowBaseline = 452, kRangeBaseline = 501;
// Without prices: the max line stays, with a note under it.
constexpr int kNoPricesLineY = kChartTop - 1, kNoPricesBaseline = 472;
// Internet badge: top of the right side; it may cover the date or the weather.
constexpr int kRightX = 346, kBadgeY = 16, kBadgeH = 46;
// Status line: under the date, or bottom right when there is no price chart.
constexpr int kStatusUnderDateBaseline = 304, kStatusRight = 933, kStatusBaseline = 524;

const char *const kMonths[12] = {"januari", "februari", "maart",     "april",   "mei",      "juni",
                                 "juli",    "augustus", "september", "oktober", "november", "december"};

// ------------------------------------------------------------ text helpers

int textWidth(const GFXfont *f, const char *s) {
    if (!s || !*s) return 0;
    int32_t x = 0, y = 100, x1, y1, w, h;
    get_text_bounds(f, s, &x, &y, &x1, &y1, &w, &h, nullptr);
    return w;
}

// Draws UTF-8 text with its baseline at y. Returns the x after the text.
int text(uint8_t *fb, const GFXfont *f, int x, int y, const char *s, uint8_t fg = kBlack,
         uint8_t bg = kWhite) {
    if (!s || !*s) return x;
    FontProperties p = {};
    p.fg_color = fg;
    p.bg_color = bg;
    p.fallback_glyph = '?';
    p.flags = 0;
    int32_t cx = x, cy = y;
    write_mode(f, s, &cx, &cy, fb, BLACK_ON_WHITE, &p);
    return cx;
}

void textRight(uint8_t *fb, const GFXfont *f, int right, int y, const char *s, uint8_t fg = kBlack,
               uint8_t bg = kWhite) {
    text(fb, f, right - textWidth(f, s), y, s, fg, bg);
}

// ------------------------------------------------------------ shapes

void dashedHLine(uint8_t *fb, int x, int y, int len, uint8_t level) {
    for (int i = 0; i < len; i += 6) epd_fill_rect(x + i, y, i + 3 <= len ? 3 : len - i, 1, c8(level), fb);
}

void upper(char *s) {
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 'a' + 'A');
}

// ------------------------------------------------------------ weather icons

// Lucide line icons, pre-rendered to 4-bit bitmaps (see tools/icons).
void blitIcon(uint8_t *fb, const uint8_t *data, int cx, int cy) {
    const int n = kWeatherIconSize, x0 = cx - n / 2, y0 = cy - n / 2;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            uint8_t b = data[(y * n + x) / 2];
            uint8_t v = (x % 2) ? (b >> 4) : (b & 0x0F);
            const int px = x0 + x, py = y0 + y; // the icon's empty margin may stick out
            if (v < 15 && px >= 0 && py >= 0 && px < EPD_WIDTH && py < EPD_HEIGHT) epd_draw_pixel(px, py, c8(v), fb);
        }
}

void weatherIcon(uint8_t *fb, WeatherIcon icon, int cx, int cy) {
    const uint8_t *data = nullptr;
    switch (icon) {
    case WeatherIcon::Zon: data = kIcon_sun; break;
    case WeatherIcon::HalfBewolkt: data = kIcon_cloud_sun; break;
    case WeatherIcon::Bewolkt: data = kIcon_cloud; break;
    case WeatherIcon::Mist: data = kIcon_cloud_fog; break;
    case WeatherIcon::Motregen: data = kIcon_cloud_drizzle; break;
    case WeatherIcon::Regen: data = kIcon_cloud_rain; break;
    case WeatherIcon::Sneeuw: data = kIcon_cloud_snow; break;
    case WeatherIcon::Onweer: data = kIcon_cloud_lightning; break;
    case WeatherIcon::Onbekend: break;
    }
    if (data) blitIcon(fb, data, cx, cy);
}

// ------------------------------------------------------------ sections

// Joins a day's pickups on one line; when they don't fit, "Restafval +2".
void agendaLine(const AgendaDay &day, char *buf, size_t len) {
    buf[0] = 0;
    for (size_t k = 0; k < day.itemCount; k++) {
        char candidate[160];
        snprintf(candidate, sizeof candidate, "%s%s%s", buf, k ? ", " : "", day.items[k]->label);
        if (textWidth(kItem, candidate) > kAgendaRight - kAgendaX && k > 0) {
            snprintf(buf, len, "%s +%u", day.items[0]->label, (unsigned)(day.itemCount - 1));
            return;
        }
        snprintf(buf, len, "%s", candidate);
    }
}

void drawAgenda(uint8_t *fb, const ScreenData &d) {
    AgendaDay days[kAgendaRows];
    size_t n = d.agenda ? selectDays(*d.agenda, d.today, d.hour, days, kAgendaRows) : 0;
    if (n == 0) {
        text(fb, kLabel, kAgendaX, kAgendaFirstHeading, "AFVALKALENDER");
        text(fb, kItem, kAgendaX, kAgendaFirstHeading + kAgendaItemOffset, "Geen ophaaldagen", kDark);
        return;
    }
    for (size_t i = 0; i < n; i++) {
        const AgendaDay &day = days[i];
        const int hb = kAgendaFirstHeading + kAgendaPitch * (int)i;
        const bool today = sameDay(day.day, d.today);
        const uint8_t fg = today ? kWhite : kBlack, bg = today ? kBlack : kWhite;
        if (today) epd_fill_rect(0, hb - kAgendaFirstHeading, kAgendaRight, kAgendaPitch, c8(kBlack), fb);
        char heading[40], line[160];
        dayHeading(day.day, d.today, heading, sizeof heading);
        upper(heading);
        agendaLine(day, line, sizeof line);
        text(fb, kLabel, kAgendaX, hb, heading, fg, bg);
        text(fb, kItem, kAgendaX, hb + kAgendaItemOffset, line, fg, bg);
        if (i + 1 < n && !today) epd_fill_rect(kAgendaX, hb + kAgendaDividerOffset, kAgendaRight - kAgendaX, 1, c8(kBlack), fb);
    }
}

void drawDate(uint8_t *fb, const ScreenData &d) {
    char day[8], month[16];
    snprintf(day, sizeof day, "%d", d.today.d);
    snprintf(month, sizeof month, "%s", kMonths[(d.today.m + 11) % 12]);
    upper(month);
    text(fb, kDay, kDateCx - textWidth(kDay, day) / 2, kDayBaseline, day);
    text(fb, kMedium, kDateCx - textWidth(kMedium, month) / 2, kMonthBaseline, month);
}

void drawWeather(uint8_t *fb, const ScreenData &d) {
    const Weather *w = d.weather;
    text(fb, kPlace, kPlaceX, kPlaceBaseline, d.place);
    if (!w || !w->valid) {
        text(fb, kLabel, kPlaceX, kMinBaseline, "Geen weerdata", kDark);
        return;
    }
    weatherIcon(fb, w->icon, kWeatherCx, kWeatherCy);
    char t[16];
    text(fb, kLabel, kPlaceX, kMinBaseline, "min:");
    snprintf(t, sizeof t, "%d\xC2\xB0", (int)lroundf(w->min));
    textRight(fb, kLabel, kMinMaxRight, kMinBaseline, t);
    text(fb, kLabel, kPlaceX, kMaxBaseline, "max:");
    snprintf(t, sizeof t, "%d\xC2\xB0", (int)lroundf(w->max));
    textRight(fb, kLabel, kMinMaxRight, kMaxBaseline, t);
    snprintf(t, sizeof t, "%d\xC2\xB0", (int)lroundf(w->now));
    textRight(fb, kTemp, kTempRight, kTempBaseline, t);
}

void drawPrices(uint8_t *fb, const ScreenData &d) {
    const PriceSeries *p = d.prices;
    float max = 0;
    size_t maxIdx = 0;
    if (!p || !priceMax(*p, max, maxIdx)) {
        // Neither source has prices: the max line stays, with a note under it.
        const char *msg = "Energieprijzen niet beschikbaar";
        dashedHLine(fb, kChartX, kNoPricesLineY, kMaxLineRight - kChartX, kBlack);
        text(fb, kMedium, (kChartX + kMaxLineRight) / 2 - textWidth(kMedium, msg) / 2, kNoPricesBaseline, msg);
        return;
    }
    float min = 0, lowest = max;
    for (size_t i = 0; i < p->count; i++) {
        if (!p->points[i].valid) continue;
        if (p->points[i].price < min) min = p->points[i].price;
        if (p->points[i].price < lowest) lowest = p->points[i].price;
    }
    float top = max > 0 ? max : 0.01f;
    float range = top - min;
    if (range <= 0) range = 0.01f;
    const int chartH = kChartBottom - kChartTop;
    const int zeroY = kChartBottom - (int)((0 - min) / range * chartH);
    auto yFor = [&](float v) { return kChartBottom - (int)((v - min) / range * chartH); };
    const int cur = currentIndex(*p, d.nowUtc);

    // Hour labels every 3 hours on whole local hours, across the whole window,
    // so the axis stays complete even when the data stops early.
    const int64_t start = priceStartUtc(*p);
    for (int q = 0; q < (int)kMaxPrices; q++) {
        int64_t local = start + (int64_t)q * 900 + d.utcOffsetSec;
        int minuteOfDay = (int)(((local % 86400) + 86400) % 86400 / 60);
        if (minuteOfDay % 180 != 0) continue;
        const int x = kChartX + q * kSlot + kBarW / 2;
        epd_fill_rect(x, kChartBottom + 1, 1, 7, c8(kBlack), fb);
        char hh[8];
        snprintf(hh, sizeof hh, "%d:00", minuteOfDay / 60);
        text(fb, kHours, x - textWidth(kHours, hh) / 2, kHourBaseline, hh);
    }
    // Bars by time: an hourly (PT60M or EnergyZero) interval covers 4 slots.
    int endSlot = 0;
    for (size_t i = 0; i < p->count; i++) {
        const PricePoint &pt = p->points[i];
        const int s0 = priceSlot(*p, i);
        int n = priceSlots(*p, i);
        if (s0 + n > endSlot) endSlot = s0 + n;
        if (!pt.valid || s0 >= (int)kMaxPrices) continue;
        if (s0 + n > (int)kMaxPrices) n = (int)kMaxPrices - s0;
        const int y = yFor(pt.price);
        const uint8_t level = (int)i == cur ? kBlack : kMid;
        for (int k = 0; k < n; k++) { // an hour is drawn as 4 equal quarter bars
            const int x = kChartX + (s0 + k) * kSlot;
            if (y < zeroY) epd_fill_rect(x, y, kBarW, zeroY - y, c8(level), fb);
            else epd_fill_rect(x, zeroY, kBarW, y - zeroY + 1, c8(level), fb);
        }
    }
    // Data that stops early (tomorrow's prices are published in the afternoon,
    // sometimes late): say so in the empty part instead of leaving it blank.
    if (endSlot <= (int)kMaxPrices - 8) {
        const char *msg = "nog niet bekend";
        const int x0 = kChartX + endSlot * kSlot, room = kChartW - endSlot * kSlot;
        if (textWidth(kHours, msg) <= room)
            text(fb, kHours, x0 + (room - textWidth(kHours, msg)) / 2, zeroY - 12, msg, kDark);
    }
    epd_fill_rect(kChartX, zeroY, kChartW - (kSlot - kBarW), 1, c8(kBlack), fb);
    dashedHLine(fb, kChartX, kChartTop - 1, kMaxLineRight - kChartX, kBlack);

    char a[24], b[24], label[56];
    formatEuro(lowest, a, sizeof a);
    formatEuro(max, b, sizeof b);
    snprintf(label, sizeof label, "%s \xE2\x80\x93 %s", a, b);
    text(fb, kLabel, kPriceX, kRangeBaseline, label);
    if (cur >= 0 && p->points[cur].valid) {
        formatEuro(p->points[cur].price, a, sizeof a);
        text(fb, kNow, kPriceX, kNowBaseline, a);
        // Marks the current bar with a small triangle on the max line.
        const int cx = kChartX + priceSlot(*p, cur) * kSlot + kBarW / 2;
        for (int row = 0; row < 5; row++) epd_draw_hline(cx - 4 + row, kChartTop - 2 + row, 9 - 2 * row, c8(kBlack), fb);
    } else {
        text(fb, kNow, kPriceX, kNowBaseline, "\xE2\x82\xAC \xE2\x80\x93");
    }
}

void drawBadge(uint8_t *fb, const ScreenData &d) {
    Badge b = badgeFor(d.wan);
    if (b == Badge::None) return;
    char msg[48];
    badgeText(b, d.wan1Name, d.wan2Name, msg, sizeof msg);
    const bool outlined = b == Badge::BackupDown;
    const int w = textWidth(kBodyBold, msg) + 86;
    const uint8_t fg = outlined ? kBlack : kWhite, bg = outlined ? kWhite : kBlack;
    if (outlined) {
        for (int i = 0; i < 3; i++) epd_draw_rect(kRightX + i, kBadgeY + i, w - 2 * i, kBadgeH - 2 * i, c8(kBlack), fb);
    } else {
        epd_fill_rect(kRightX, kBadgeY, w, kBadgeH, c8(kBlack), fb);
    }
    // Warning triangle with an exclamation mark.
    const int tx = kRightX + 34, ty = kBadgeY + 7;
    for (int row = 0; row < 32; row++)
        epd_draw_hline(tx - row * 5 / 8, ty + row, row * 5 / 4 + 1, c8(fg), fb);
    epd_fill_rect(tx - 2, ty + 10, 5, 12, c8(bg), fb);
    epd_fill_rect(tx - 2, ty + 25, 5, 4, c8(bg), fb);
    text(fb, kBodyBold, kRightX + 66, kBadgeY + 34, msg, fg, bg);
}

void hhmmLocal(int64_t utc, int32_t offset, char *buf, size_t len) {
    int64_t local = utc + offset;
    int minuteOfDay = (int)(((local % 86400) + 86400) % 86400 / 60);
    snprintf(buf, len, "%02d:%02d", minuteOfDay / 60, minuteOfDay % 60);
}

// "bijgewerkt: 01:46", after anything that is wrong or old.
void drawStatus(uint8_t *fb, const ScreenData &d) {
    static const char *const kNames[kSourceCount] = {"afval", "weer", "prijzen", "router"};
    char line[200] = "";
    size_t used = 0;
    if (!d.wifiOk) used += snprintf(line + used, sizeof line - used, "Geen WiFi  \xC2\xB7  ");
    if (d.prices && d.prices->fallback)
        used += snprintf(line + used, sizeof line - used, "prijzen deels EnergyZero  \xC2\xB7  ");
    for (size_t s = 0; s < kSourceCount && used < sizeof line; s++) {
        if (!isStale(d.fresh, (Source)s, d.nowUtc)) continue;
        if (d.fresh.lastOkUtc[s] == 0) {
            used += snprintf(line + used, sizeof line - used, "%s: geen data  \xC2\xB7  ", kNames[s]);
        } else {
            char hhmm[8];
            hhmmLocal(d.fresh.lastOkUtc[s], d.utcOffsetSec, hhmm, sizeof hhmm);
            used += snprintf(line + used, sizeof line - used, "%s van %s  \xC2\xB7  ", kNames[s], hhmm);
        }
    }
    if (used < sizeof line) snprintf(line + used, sizeof line - used, "bijgewerkt: %s", d.updated);
    float unusedMax;
    size_t unusedIdx;
    const bool chart = d.prices && priceMax(*d.prices, unusedMax, unusedIdx);
    const int room = chart ? 2 * (kDateCx - kChartX) : kStatusRight - kChartX;
    if (textWidth(kStatus, line) > room) {
        // Too many problems to list: count them instead.
        int stale = 0;
        for (size_t s = 0; s < kSourceCount; s++) stale += isStale(d.fresh, (Source)s, d.nowUtc);
        snprintf(line, sizeof line, "%s%d bronnen niet actueel  \xC2\xB7  bijgewerkt: %s",
                 d.wifiOk ? "" : "Geen WiFi  \xC2\xB7  ", stale, d.updated);
    }
    if (chart) text(fb, kStatus, kDateCx - textWidth(kStatus, line) / 2, kStatusUnderDateBaseline, line);
    else textRight(fb, kStatus, kStatusRight, kStatusBaseline, line);
}

} // namespace

void renderHome(uint8_t *fb, const ScreenData &d) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    drawAgenda(fb, d);
    drawDate(fb, d);
    drawWeather(fb, d);
    drawPrices(fb, d);
    drawStatus(fb, d);
    drawBadge(fb, d); // last: it may cover the date or the weather
}

void renderMessage(uint8_t *fb, const char *title, const char *detail) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    text(fb, kLarge, (EPD_WIDTH - textWidth(kLarge, title)) / 2, 250, title);
    if (detail && *detail) text(fb, kBody, (EPD_WIDTH - textWidth(kBody, detail)) / 2, 310, detail, kDark);
}

} // namespace ui
