#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "epd_driver.h"
#include "fonts/digits84.h"
#include "fonts/text9.h"
#include "fonts/text12.h"
#include "fonts/text12b.h"
#include "fonts/text16.h"
#include "fonts/text16b.h"
#include "fonts/text28.h"
#include "weather_icons.h"

namespace ui {

namespace {

using namespace home;

// 4-bit gray levels: 0 = black, 15 = white.
constexpr uint8_t kBlack = 0, kDark = 5, kMid = 9, kLight = 12, kWhite = 15;
inline uint8_t c8(uint8_t level4) { return (uint8_t)(level4 * 17); }

const GFXfont *const kTiny = &Text9;
const GFXfont *const kSmall = &Text12;
const GFXfont *const kSmallBold = &Text12b;
const GFXfont *const kBody = &Text16;
const GFXfont *const kBodyBold = &Text16b;
const GFXfont *const kLarge = &Text28;
const GFXfont *const kHuge = &Digits84; // digits, '-', ' ' and the degree sign only

constexpr int kMargin = 28;

// Left column: agenda.
constexpr int kAgendaX = kMargin, kAgendaW = 270, kAgendaTop = 64, kAgendaBottom = 516;
constexpr int kDividerX = 318;

// Right side.
constexpr int kRightX = 346;
constexpr int kBadgeY = 16, kBadgeH = 46;  // top of the right column, above the date
constexpr int kDateBaseline = 195; // digits' top lines up with the first agenda heading
constexpr int kChartX = kRightX, kChartTop = 340, kChartBottom = 460, kChartW = 336;
constexpr int kChartLabelBaseline = 318;
constexpr int kWeatherCx = 836, kWeatherCy = 132;
constexpr int kTempBaseline = 398, kTempRight = EPD_WIDTH - kMargin;
constexpr int kFooterBaseline = 526;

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

void dottedHLine(uint8_t *fb, int x, int y, int len, uint8_t level) {
    for (int i = 0; i < len; i += 8) epd_fill_rect(x + i, y, 4, 2, c8(level), fb);
}

// ------------------------------------------------------------ weather icons

// Lucide line icons, pre-rendered to 4-bit bitmaps (see tools/icons).
void blitIcon(uint8_t *fb, const uint8_t *data, int cx, int cy) {
    const int n = kWeatherIconSize, x0 = cx - n / 2, y0 = cy - n / 2;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            uint8_t b = data[(y * n + x) / 2];
            uint8_t v = (x % 2) ? (b >> 4) : (b & 0x0F);
            if (v < 15) epd_draw_pixel(x0 + x, y0 + y, c8(v), fb);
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
    else text(fb, kLarge, cx - 12, cy + 20, "?");
}

// ------------------------------------------------------------ sections

void drawAgenda(uint8_t *fb, const ScreenData &d) {
    AgendaDay days[6];
    size_t n = d.agenda ? selectDays(*d.agenda, d.today, d.hour, days, 6) : 0;
    if (n == 0) {
        text(fb, kBody, kAgendaX, kAgendaTop + 30, "Geen ophaaldagen", kDark);
        text(fb, kBody, kAgendaX, kAgendaTop + 68, "bekend", kDark);
        return;
    }
    int y = kAgendaTop;
    for (size_t i = 0; i < n; i++) {
        const AgendaDay &day = days[i];
        const bool isToday = sameDay(day.day, d.today);
        const GFXfont *itemFont = isToday ? kBodyBold : kBody;

        // Lay the items out first, so a day that doesn't fit is left out whole.
        char lines[kMaxItemsPerDay][64];
        int lineCount = 0;
        for (size_t k = 0; k < day.itemCount; k++) {
            const char *label = day.items[k]->label;
            if (lineCount > 0) {
                char candidate[64];
                snprintf(candidate, sizeof candidate, "%s, %s", lines[lineCount - 1], label);
                if (textWidth(itemFont, candidate) <= kAgendaW) {
                    memcpy(lines[lineCount - 1], candidate, sizeof candidate);
                    continue;
                }
                strncat(lines[lineCount - 1], ",", sizeof lines[0] - strlen(lines[lineCount - 1]) - 1);
            }
            snprintf(lines[lineCount++], sizeof lines[0], "%s", label);
        }
        // Days are separated by a thin line; the heading and its items stay together.
        const int top = y + (i > 0 ? 20 : 0);
        const int contentH = 30 + lineCount * 38 + 10;
        if (top + contentH > kAgendaBottom) break;
        if (i > 0) epd_fill_rect(kAgendaX, y, kAgendaW, 2, c8(kMid), fb);

        char heading[40];
        dayHeading(day.day, d.today, heading, sizeof heading);
        text(fb, kBodyBold, kAgendaX, top + 30, heading);
        for (int l = 0; l < lineCount; l++) text(fb, itemFont, kAgendaX, top + 30 + 38 * (l + 1), lines[l]);
        y = top + contentH + 14;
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

void drawDate(uint8_t *fb, const ScreenData &d) {
    char day[8];
    snprintf(day, sizeof day, "%d", d.today.d);
    char date[16];
    shortDate(d.today, date, sizeof date); // "12 dec"
    const char *month = strchr(date, ' ');
    month = month ? month + 1 : "";
    int x = text(fb, kHuge, kRightX, kDateBaseline, day);
    x = text(fb, kLarge, x + 14, kDateBaseline, month);
    char wd[16];
    snprintf(wd, sizeof wd, "%s", weekdayName(weekday(d.today)));
    for (char *c = wd; *c; c++)
        if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 'a' + 'A');
    // Centred under "12 dec".
    text(fb, kBody, kRightX + (x - kRightX - textWidth(kBody, wd)) / 2, kDateBaseline + 44, wd); // "ZATERDAG"
}

// Centred on the weather icon, but never past the right margin.
void textUnderIcon(uint8_t *fb, const GFXfont *f, int y, const char *s, uint8_t fg = kBlack) {
    int w = textWidth(f, s), x = kWeatherCx - w / 2;
    if (x + w > kTempRight) x = kTempRight - w;
    text(fb, f, x, y, s, fg);
}

void drawWeather(uint8_t *fb, const ScreenData &d) {
    const Weather *w = d.weather;
    if (!w || !w->valid) {
        weatherIcon(fb, WeatherIcon::Onbekend, kWeatherCx, kWeatherCy);
        textUnderIcon(fb, kBody, kTempBaseline, "Geen weerdata", kDark);
    } else {
        weatherIcon(fb, w->icon, kWeatherCx, kWeatherCy);
        char t[16];
        snprintf(t, sizeof t, "%d\xC2\xB0", (int)lroundf(w->now));
        textUnderIcon(fb, kHuge, kTempBaseline, t);
        char range[32];
        snprintf(range, sizeof range, "%d\xC2\xB0 / %d\xC2\xB0", (int)lroundf(w->min), (int)lroundf(w->max));
        textUnderIcon(fb, kSmall, kTempBaseline + 34, range, kDark);
    }
    textUnderIcon(fb, kBody, kTempBaseline + 72, d.place);
}

void drawPrices(uint8_t *fb, const ScreenData &d) {
    const PriceSeries *p = d.prices;
    float max = 0;
    size_t maxIdx = 0;
    if (!p || !priceMax(*p, max, maxIdx)) {
        text(fb, kBody, kChartX, kChartBottom - 20, "Geen prijzen", kDark);
        return;
    }
    float min = 0;
    for (size_t i = 0; i < p->count; i++)
        if (p->points[i].valid && p->points[i].price < min) min = p->points[i].price;
    float top = max > 0 ? max : 0.01f;
    float range = top - min;
    if (range <= 0) range = 0.01f;
    const int chartH = kChartBottom - kChartTop;
    const int zeroY = kChartBottom - (int)((0 - min) / range * chartH);
    auto yFor = [&](float v) { return kChartBottom - (int)((v - min) / range * chartH); };

    const int slot = kChartW / (int)kMaxPrices; // 7 px per quarter
    const int cur = currentIndex(*p, d.nowUtc);

    // Hour ticks every 3 hours on whole local hours, across the whole 12-hour
    // window, so the axis stays complete even when the data stops early.
    const int64_t start = priceStartUtc(*p);
    for (int q = 0; q < (int)kMaxPrices; q++) {
        int64_t local = start + (int64_t)q * 900 + d.utcOffsetSec;
        int minuteOfDay = (int)(((local % 86400) + 86400) % 86400 / 60);
        if (minuteOfDay % 180 != 0) continue;
        const int x = kChartX + q * slot;
        epd_fill_rect(x, kChartBottom + 2, 2, 8, c8(kDark), fb);
        char hh[4];
        snprintf(hh, sizeof hh, "%02d", minuteOfDay / 60);
        text(fb, kSmall, x - 2, kChartBottom + 36, hh, kDark);
    }
    // Bars by time: an hourly (PT60M) interval is 4 slots wide.
    for (size_t i = 0; i < p->count; i++) {
        const PricePoint &pt = p->points[i];
        const int s0 = priceSlot(*p, i);
        if (!pt.valid || s0 >= (int)kMaxPrices) continue;
        int n = priceSlots(*p, i);
        if (s0 + n > (int)kMaxPrices) n = (int)kMaxPrices - s0;
        const int x = kChartX + s0 * slot, w = n * slot - 2;
        int y = yFor(pt.price);
        const uint8_t level = (int)i == cur ? kBlack : kMid;
        if (y < zeroY) epd_fill_rect(x, y, w, zeroY - y, c8(level), fb);
        else epd_fill_rect(x, zeroY, w, y - zeroY + 1, c8(level), fb);
    }
    // Data that stops early (tomorrow's prices are published in the afternoon,
    // sometimes late): say so in the empty part instead of leaving it blank.
    int endSlot = 0;
    for (size_t i = 0; i < p->count; i++) {
        const int e = priceSlot(*p, i) + priceSlots(*p, i);
        if (e > endSlot) endSlot = e;
    }
    if (endSlot <= (int)kMaxPrices - 8) {
        const char *msg = "nog niet bekend";
        const int x0 = kChartX + endSlot * slot, room = kChartW - endSlot * slot;
        if (textWidth(kSmall, msg) > room) msg = "onbekend";
        if (textWidth(kSmall, msg) <= room)
            text(fb, kSmall, x0 + (room - textWidth(kSmall, msg)) / 2, zeroY - 12, msg, kDark);
    }
    // Baseline and max line.
    epd_fill_rect(kChartX - 4, zeroY, kChartW + 8, 2, c8(kBlack), fb);
    dottedHLine(fb, kChartX - 4, yFor(max) - 1, kChartW + 8, kBlack);

    char label[32], euro[24];
    if (cur >= 0 && p->points[cur].valid) {
        formatEuro(p->points[cur].price, euro, sizeof euro);
        snprintf(label, sizeof label, "Nu %s", euro);
        // Mark the current bar with a small triangle above it.
        const int cx = kChartX + priceSlot(*p, cur) * slot + (priceSlots(*p, cur) * slot - 2) / 2, ty = yFor(p->points[cur].price) - 16;
        for (int row = 0; row < 10; row++) epd_draw_hline(cx - (9 - row) / 2 - 1, ty + row, 9 - row + 2, c8(kBlack), fb);
    } else {
        snprintf(label, sizeof label, "Nu onbekend");
    }
    text(fb, kBodyBold, kChartX, kChartLabelBaseline, label);
    formatEuro(max, euro, sizeof euro);
    snprintf(label, sizeof label, "max %s", euro);
    textRight(fb, kSmall, kChartX + kChartW, kChartLabelBaseline, label, kDark);
}

void hhmmLocal(int64_t utc, int32_t offset, char *buf, size_t len) {
    int64_t local = utc + offset;
    int minuteOfDay = (int)(((local % 86400) + 86400) % 86400 / 60);
    snprintf(buf, len, "%02d:%02d", minuteOfDay / 60, minuteOfDay % 60);
}

void drawFooter(uint8_t *fb, const ScreenData &d) {
    static const char *const kNames[kSourceCount] = {"afval", "weer", "prijzen", "router"};
    char line[160] = "";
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
    if (used < sizeof line) snprintf(line + used, sizeof line - used, "bijgewerkt %s", d.updated);
    if (textWidth(kTiny, line) > EPD_WIDTH - kMargin - kRightX) {
        // Too many problems to list: count them instead.
        int stale = 0;
        for (size_t s = 0; s < kSourceCount; s++) stale += isStale(d.fresh, (Source)s, d.nowUtc);
        snprintf(line, sizeof line, "%s%d bronnen niet actueel  \xC2\xB7  bijgewerkt %s",
                 d.wifiOk ? "" : "Geen WiFi  \xC2\xB7  ", stale, d.updated);
    }
    textRight(fb, kTiny, EPD_WIDTH - kMargin, kFooterBaseline, line, kDark);
}

} // namespace

void renderHome(uint8_t *fb, const ScreenData &d) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    epd_fill_rect(kDividerX, kMargin, 3, EPD_HEIGHT - 2 * kMargin, c8(kBlack), fb);
    drawAgenda(fb, d);
    drawBadge(fb, d);
    drawDate(fb, d);
    drawWeather(fb, d);
    drawPrices(fb, d);
    drawFooter(fb, d);
}

Box regionBox(Region r) {
    switch (r) {
    case kRegionAgenda: return {0, 0, 316, EPD_HEIGHT};                     // left of the divider
    case kRegionBadge: return {322, 0, 448, kBadgeY + kBadgeH + 4};         // above the date
    case kRegionDate: return {322, 66, 420, 192};                           // "12 dec" + weekday
    case kRegionWeather: return {736, 0, EPD_WIDTH - 736, 506};             // icon, temperatures, place
    case kRegionPrices: return {322, 258, 420, 248};                        // label + chart + hours
    case kRegionFooter: return {322, 506, EPD_WIDTH - 322, EPD_HEIGHT - 506};
    }
    return {0, 0, EPD_WIDTH, EPD_HEIGHT};
}

void renderMessage(uint8_t *fb, const char *title, const char *detail) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    text(fb, kLarge, (EPD_WIDTH - textWidth(kLarge, title)) / 2, 250, title);
    if (detail && *detail) text(fb, kBody, (EPD_WIDTH - textWidth(kBody, detail)) / 2, 310, detail, kDark);
}

} // namespace ui
