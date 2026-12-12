#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "epd_driver.h"
#include "fonts/digits72.h"
#include "fonts/text9.h"
#include "fonts/text12.h"
#include "fonts/text12b.h"
#include "fonts/text16.h"
#include "fonts/text16b.h"
#include "fonts/text28.h"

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
const GFXfont *const kHuge = &Digits72; // digits, '-', ' ' and the degree sign only

constexpr int kMargin = 28;

// Left column: agenda.
constexpr int kAgendaX = kMargin, kAgendaW = 270, kAgendaTop = 64, kAgendaBottom = 516;
constexpr int kDividerX = 318;

// Right side.
constexpr int kRightX = 346;
constexpr int kBadgeY = 22, kBadgeH = 50;
constexpr int kDateBaseline = 208;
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

void fillCircle(uint8_t *fb, int cx, int cy, int r, uint8_t level) {
    for (int dy = -r; dy <= r; dy++) {
        int dx = (int)sqrtf((float)(r * r - dy * dy));
        epd_draw_hline(cx - dx, cy + dy, 2 * dx + 1, c8(level), fb);
    }
}

// A line `w` pixels thick with round ends.
void thickLine(uint8_t *fb, int x0, int y0, int x1, int y1, int w, uint8_t level) {
    int steps = (int)fmaxf(fabsf((float)(x1 - x0)), fabsf((float)(y1 - y0)));
    if (steps == 0) steps = 1;
    for (int i = 0; i <= steps; i++) {
        int x = x0 + (x1 - x0) * i / steps, y = y0 + (y1 - y0) * i / steps;
        fillCircle(fb, x, y, w / 2, level);
    }
}

void dottedHLine(uint8_t *fb, int x, int y, int len, uint8_t level) {
    for (int i = 0; i < len; i += 8) epd_fill_rect(x + i, y, 4, 2, c8(level), fb);
}

// ------------------------------------------------------------ weather icons

// Cloud outline like the sketch: a black border around a white inside. The
// shape is a union of three circles and a flat base; the border is every
// inside pixel that has an outside pixel within `border`.
struct CloudShape {
    int cx, cy, s;
    bool inside(int x, int y) const {
        auto in = [&](int ox, int oy, int r) { return (x - ox) * (x - ox) + (y - oy) * (y - oy) <= r * r; };
        if (in(cx - s / 2, cy + s / 8, s / 3)) return true;
        if (in(cx + s / 10, cy - s / 8, s / 2)) return true;
        if (in(cx + s / 2 + s / 10, cy + s / 6, s / 3)) return true;
        return x >= cx - s / 2 && x <= cx + s / 2 + s / 10 && y >= cy + s / 8 && y <= cy + s / 8 + s / 3 + s / 12;
    }
};

void cloud(uint8_t *fb, int cx, int cy, int s) {
    const CloudShape shape{cx, cy, s};
    const int border = s / 11;
    const int x0 = cx - s / 2 - s / 3, x1 = cx + s / 2 + s / 10 + s / 3;
    const int y0 = cy - s / 8 - s / 2, y1 = cy + s / 8 + s / 3 + s / 12;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            if (!shape.inside(x, y)) continue;
            bool edge = false;
            for (int k = 0; k < 16 && !edge; k++) {
                float a = k * 3.14159265f / 8;
                edge = !shape.inside(x + (int)lroundf(cosf(a) * border), y + (int)lroundf(sinf(a) * border));
            }
            epd_draw_pixel(x, y, c8(edge ? kBlack : kWhite), fb);
        }
}

void sun(uint8_t *fb, int cx, int cy, int r) {
    for (int i = 0; i < 8; i++) {
        float a = i * 3.14159265f / 4;
        thickLine(fb, cx + (int)(cosf(a) * r * 1.45f), cy + (int)(sinf(a) * r * 1.45f),
                  cx + (int)(cosf(a) * r * 1.9f), cy + (int)(sinf(a) * r * 1.9f), 8, kBlack);
    }
    fillCircle(fb, cx, cy, r, kBlack);
}

void weatherIcon(uint8_t *fb, WeatherIcon icon, int cx, int cy) {
    const int s = 130; // overall cloud size
    switch (icon) {
    case WeatherIcon::Zon:
        sun(fb, cx, cy + 10, 48);
        break;
    case WeatherIcon::HalfBewolkt:
        sun(fb, cx - 50, cy - 25, 36);
        cloud(fb, cx + 15, cy + 20, s * 3 / 4);
        break;
    case WeatherIcon::Bewolkt:
        cloud(fb, cx, cy, s);
        break;
    case WeatherIcon::Mist:
        for (int i = 0; i < 4; i++)
            thickLine(fb, cx - 90 + (i % 2) * 20, cy - 40 + i * 30, cx + 90 - (i % 2) * 20, cy - 40 + i * 30, 10,
                      kBlack);
        break;
    case WeatherIcon::Regen:
        cloud(fb, cx, cy - 30, s);
        for (int i = 0; i < 4; i++) {
            int x = cx - 60 + i * 40, y = cy + 60 + (i % 2) * 18;
            thickLine(fb, x + 12, y, x - 4, y + 40, 8, kBlack);
        }
        break;
    case WeatherIcon::Sneeuw:
        cloud(fb, cx, cy - 30, s);
        for (int i = 0; i < 4; i++) {
            int x = cx - 60 + i * 40, y = cy + 75 + (i % 2) * 22;
            thickLine(fb, x - 12, y, x + 12, y, 5, kBlack);
            thickLine(fb, x - 7, y - 10, x + 7, y + 10, 5, kBlack);
            thickLine(fb, x + 7, y - 10, x - 7, y + 10, 5, kBlack);
        }
        break;
    case WeatherIcon::Onweer:
        cloud(fb, cx, cy - 30, s);
        thickLine(fb, cx + 10, cy + 50, cx - 15, cy + 85, 10, kBlack);
        thickLine(fb, cx - 15, cy + 85, cx + 12, cy + 85, 10, kBlack);
        thickLine(fb, cx + 12, cy + 85, cx - 12, cy + 125, 10, kBlack);
        break;
    case WeatherIcon::Onbekend:
        text(fb, kLarge, cx - 12, cy + 20, "?");
        break;
    }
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
    const int tx = kRightX + 34, ty = kBadgeY + 9;
    for (int row = 0; row < 32; row++)
        epd_draw_hline(tx - row * 5 / 8, ty + row, row * 5 / 4 + 1, c8(fg), fb);
    epd_fill_rect(tx - 2, ty + 10, 5, 12, c8(bg), fb);
    epd_fill_rect(tx - 2, ty + 25, 5, 4, c8(bg), fb);
    text(fb, kBodyBold, kRightX + 66, kBadgeY + 36, msg, fg, bg);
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
    epd_fill_rect(kRightX, kDateBaseline + 22, x - kRightX, 4, c8(kBlack), fb);
    char wd[16];
    snprintf(wd, sizeof wd, "%s", weekdayName(weekday(d.today)));
    for (char *c = wd; *c; c++)
        if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 'a' + 'A');
    text(fb, kBody, kRightX, kDateBaseline + 62, wd); // "ZATERDAG"
}

void drawWeather(uint8_t *fb, const ScreenData &d) {
    const Weather *w = d.weather;
    if (!w || !w->valid) {
        weatherIcon(fb, WeatherIcon::Onbekend, kWeatherCx, kWeatherCy);
        textRight(fb, kBody, kTempRight, kTempBaseline, "Geen weerdata", kDark);
    } else {
        weatherIcon(fb, w->icon, kWeatherCx, kWeatherCy);
        char t[16];
        snprintf(t, sizeof t, "%d\xC2\xB0", (int)lroundf(w->now));
        textRight(fb, kHuge, kTempRight, kTempBaseline, t);
        char range[32];
        snprintf(range, sizeof range, "%d\xC2\xB0 / %d\xC2\xB0", (int)lroundf(w->min), (int)lroundf(w->max));
        textRight(fb, kSmall, kTempRight, kTempBaseline + 34, range, kDark);
    }
    textRight(fb, kBody, kTempRight, kTempBaseline + 72, d.place);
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
    const int barW = slot - 2;
    const int cur = currentIndex(*p, d.nowUtc);

    for (size_t i = 0; i < p->count; i++) {
        const PricePoint &pt = p->points[i];
        const int x = kChartX + (int)i * slot;
        // Hour ticks every 3 hours, on whole hours (local time).
        int64_t local = pt.fromUtc + d.utcOffsetSec;
        int minuteOfDay = (int)(((local % 86400) + 86400) % 86400 / 60);
        if (minuteOfDay % 180 == 0) {
            epd_fill_rect(x, kChartBottom + 2, 2, 8, c8(kDark), fb);
            char hh[4];
            snprintf(hh, sizeof hh, "%02d", minuteOfDay / 60);
            text(fb, kSmall, x - 2, kChartBottom + 36, hh, kDark);
        }
        if (!pt.valid) continue;
        int y = yFor(pt.price);
        const uint8_t level = (int)i == cur ? kBlack : kMid;
        if (y < zeroY) epd_fill_rect(x, y, barW, zeroY - y, c8(level), fb);
        else epd_fill_rect(x, zeroY, barW, y - zeroY + 1, c8(level), fb);
    }
    // Baseline and max line.
    epd_fill_rect(kChartX - 4, zeroY, kChartW + 8, 2, c8(kBlack), fb);
    dottedHLine(fb, kChartX - 4, yFor(max) - 1, kChartW + 8, kBlack);

    char label[32], euro[24];
    if (cur >= 0 && p->points[cur].valid) {
        formatEuro(p->points[cur].price, euro, sizeof euro);
        snprintf(label, sizeof label, "Nu %s", euro);
        // Mark the current bar with a small triangle above it.
        const int cx = kChartX + cur * slot + barW / 2, ty = yFor(p->points[cur].price) - 16;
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

void renderMessage(uint8_t *fb, const char *title, const char *detail) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    text(fb, kLarge, (EPD_WIDTH - textWidth(kLarge, title)) / 2, 250, title);
    if (detail && *detail) text(fb, kBody, (EPD_WIDTH - textWidth(kBody, detail)) / 2, 310, detail, kDark);
}

} // namespace ui
