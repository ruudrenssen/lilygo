#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "fonts/DigitsB120.h"
#include "fonts/DigitsB88.h"
#include "fonts/HelvB14.h"
#include "fonts/HelvB20.h"
#include "fonts/HelvB25.h"
#include "fonts/HelvB34.h"
#include "fonts/HelvR14.h"
#include "fonts/HelvR17.h"
#include "weather_icons.h"

namespace crow {

namespace {

using namespace home;

// Same values as GxEPD_BLACK / GxEPD_WHITE; on a GFXcanvas1 white is bit 1.
constexpr uint16_t kBlack = 0x0000, kWhite = 0xFFFF;

// Fonts (tools/fonts/make-fonts.sh). Text: X11 Adobe Helvetica, bitmap fonts
// drawn by hand for one pixel size each (sharp at small sizes, where outline
// fonts are not). Only the big digits are rendered from Roboto Condensed.
const GFXfont *const kFirstDay = &HelvB14; // first agenda day
const GFXfont *const kDay = &HelvR14;      // other agenda days, "nog niet bekend"
const GFXfont *const kItem = &HelvB25;     // agenda items
const GFXfont *const kDate = &HelvB20;     // date line, internet badge
const GFXfont *const kSmall = &HelvR17;    // place + min/max, bijgewerkt, price range
const GFXfont *const kHours = &HelvB14;    // chart hours, "+2"
const GFXfont *const kNow = &HelvB34;      // current price, message titles
const GFXfont *const kTemp = &DigitsB120;  // digits, '-', ' ' and the degree sign only
const GFXfont *const kTempSmall = &DigitsB88; // when kTemp doesn't fit (-12°)

// ---- layout, in panel pixels ----
constexpr int kPad = 14;
// Column lines, a little short of the edges.
constexpr int kLineTop = 12, kLineBottom = kHeight - 12;
// Agenda: three rows; the coming pickup is a black box (home::highlightDay).
constexpr int kAgendaRows = 3, kRowH = 90, kHeadingBase = 30, kItemBase = 64;
// Middle: date line, icon + temperature, place + min/max, bijgewerkt.
constexpr int kMidX = kMiddleLeft + kPad + 2, kMidR = kMiddleRight - kPad - 2;
constexpr int kDateBase = 36;
constexpr int kIconY = 62;                   // top of the weather icon
constexpr int kTempBase = 178, kTempGap = 10; // temperature baseline, gap after the icon
constexpr int kPlaceBase = 228, kUpdatedBase = 252;
// Internet badge: over the date line.
constexpr int kBadgeX = kMiddleLeft + 6, kBadgeY = 8, kBadgeW = kMiddleRight - kMiddleLeft - 12, kBadgeH = 40;
// Prices.
constexpr int kPrX = kPricesLeft + kPad + 2, kPrR = kWidth - kPad;
constexpr int kNowBase = 44, kRangeBase = 70;
constexpr int kSlot = 3, kBarW = 2, kChartW = kSlot * (int)kMaxPrices;
constexpr int kChartX = kPrX + (kPrR - kPrX - kChartW) / 2;
constexpr int kMaxLineY = 92, kChartTop = 94, kChartBottom = 226, kHourBase = 250;
constexpr int kNoPricesBase = 160;

const char *const kMonths[12] = {"januari", "februari", "maart",     "april",   "mei",      "juni",
                                 "juli",    "augustus", "september", "oktober", "november", "december"};

// ------------------------------------------------------------ text

// Next code point of a UTF-8 string, as the glyph code in our fonts: ASCII as
// is, ° · – € at 127..130 (tools/fonts/gfxfont.py), anything else '?'.
uint8_t nextGlyph(const char *&s) {
    const uint8_t c = (uint8_t)*s++;
    uint32_t cp = c;
    if (c >= 0xE0 && s[0] && s[1]) {
        cp = ((c & 0x0F) << 12) | ((s[0] & 0x3F) << 6) | (s[1] & 0x3F);
        s += 2;
    } else if (c >= 0xC0 && s[0]) {
        cp = ((c & 0x1F) << 6) | (s[0] & 0x3F);
        s += 1;
    }
    if (cp >= 32 && cp < 127) return (uint8_t)cp;
    switch (cp) {
    case 0xB0: return 127;
    case 0xB7: return 128;
    case 0x2013: return 129;
    case 0x20AC: return 130;
    default: return '?';
    }
}

int textWidth(const GFXfont *f, const char *s) {
    int w = 0;
    while (s && *s) {
        const uint8_t g = nextGlyph(s);
        if (g >= f->first && g <= f->last) w += f->glyph[g - f->first].xAdvance;
    }
    return w;
}

// Draws UTF-8 text with its baseline at y. Returns the x after the text.
int text(Adafruit_GFX &d, const GFXfont *f, int x, int y, const char *s, uint16_t fg = kBlack) {
    d.setFont(f);
    d.setTextSize(1);
    d.setTextWrap(false);
    d.setTextColor(fg);
    d.setCursor(x, y);
    while (s && *s) d.write(nextGlyph(s));
    return d.getCursorX();
}

void textRight(Adafruit_GFX &d, const GFXfont *f, int right, int y, const char *s, uint16_t fg = kBlack) {
    text(d, f, right - textWidth(f, s), y, s, fg);
}

void textCentre(Adafruit_GFX &d, const GFXfont *f, int cx, int y, const char *s, uint16_t fg = kBlack) {
    text(d, f, cx - textWidth(f, s) / 2, y, s, fg);
}

void upper(char *s) {
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 'a' + 'A');
}

// ------------------------------------------------------------ shapes

void dashedHLine(Adafruit_GFX &d, int x, int y, int len) {
    for (int i = 0; i < len; i += 4) d.drawFastHLine(x + i, y, i + 2 <= len ? 2 : len - i, kBlack);
}

// The panel has no gray: "gray" bars are a 50% checker pattern.
void checkerRect(Adafruit_GFX &d, int x, int y, int w, int h) {
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++)
            if (((xx + yy) & 1) == 0) d.drawPixel(xx, yy, kBlack);
}

// ------------------------------------------------------------ weather icon

const uint8_t *iconFor(WeatherIcon icon) {
    switch (icon) {
    case WeatherIcon::Zon: return kIcon_sun;
    case WeatherIcon::HalfBewolkt: return kIcon_cloud_sun;
    case WeatherIcon::Bewolkt: return kIcon_cloud;
    case WeatherIcon::Mist: return kIcon_cloud_fog;
    case WeatherIcon::Motregen: return kIcon_cloud_drizzle;
    case WeatherIcon::Regen: return kIcon_cloud_rain;
    case WeatherIcon::Sneeuw: return kIcon_cloud_snow;
    case WeatherIcon::Onweer: return kIcon_cloud_lightning;
    case WeatherIcon::Onbekend: break;
    }
    return nullptr;
}

// ------------------------------------------------------------ agenda

// Joins a day's pickups on one line. When they don't fit, only the first one,
// and returns how many were left out (drawn small as "+2").
size_t agendaLine(const AgendaDay &day, int room, char *buf, size_t len) {
    buf[0] = 0;
    for (size_t k = 0; k < day.itemCount; k++) {
        char candidate[160];
        snprintf(candidate, sizeof candidate, "%s%s%s", buf, k ? ", " : "", day.items[k]->label);
        if (textWidth(kItem, candidate) > room && k > 0) {
            snprintf(buf, len, "%s", day.items[0]->label);
            return day.itemCount - 1;
        }
        snprintf(buf, len, "%s", candidate);
    }
    return 0;
}

} // namespace

namespace detail {

void drawAgenda(Adafruit_GFX &g, const ScreenData &d) {
    const int x = kPad, room = kAgendaRight - 2 * kPad;
    AgendaDay days[kAgendaRows];
    const size_t n = d.agenda ? selectDays(*d.agenda, d.today, d.hour, days, kAgendaRows) : 0;
    if (n == 0) {
        text(g, kFirstDay, x, kHeadingBase, "AFVALKALENDER");
        text(g, kSmall, x, kItemBase, "Geen ophaaldagen");
        return;
    }
    for (size_t i = 0; i < n; i++) {
        const AgendaDay &day = days[i];
        const int top = kRowH * (int)i;
        const bool boxed = highlightDay(day.day, d.today, d.hour);
        const uint16_t fg = boxed ? kWhite : kBlack;
        if (boxed) g.fillRect(0, top, kAgendaRight, kRowH, kBlack);
        char heading[40], line[160];
        dayHeading(day.day, d.today, heading, sizeof heading);
        upper(heading);
        text(g, i == 0 ? kFirstDay : kDay, x, top + kHeadingBase, heading, fg);
        // Leave room for "+N" when not everything fits.
        size_t more = agendaLine(day, room, line, sizeof line);
        if (more && textWidth(kItem, line) + 30 > room) more = agendaLine(day, room - 30, line, sizeof line);
        const int end = text(g, kItem, x, top + kItemBase, line, fg);
        if (more) {
            char extra[8];
            snprintf(extra, sizeof extra, "+%u", (unsigned)more);
            text(g, kHours, end + 6, top + kItemBase, extra, fg);
        }
        const bool nextBoxed = i + 1 < n && highlightDay(days[i + 1].day, d.today, d.hour);
        if (i + 1 < n && !boxed && !nextBoxed) g.drawFastHLine(x, top + kRowH - 1, room, kBlack);
    }
}

void drawMiddle(Adafruit_GFX &g, const ScreenData &d) {
    // Date line: "WOENSDAG 17 DECEMBER".
    char date[48];
    snprintf(date, sizeof date, "%s %d %s", weekdayName(weekday(d.today)), d.today.d,
             kMonths[(d.today.m + 11) % 12]);
    upper(date);
    text(g, kDate, kMidX, kDateBase, date);

    const Weather *w = d.weather;
    char t[48];
    if (!w || !w->valid) {
        text(g, kNow, kMidX, kTempBase - 40, "Geen weerdata");
        text(g, kSmall, kMidX, kPlaceBase, d.place);
    } else {
        const uint8_t *icon = iconFor(w->icon);
        if (icon) g.drawBitmap(kMidX - 4, kIconY, icon, kIconSize, kIconSize, kBlack); // icon has its own margin
        snprintf(t, sizeof t, "%d\xC2\xB0", (int)lroundf(w->now));
        const int room = kMidR - (kMidX - 4 + kIconSize + kTempGap);
        const GFXfont *f = textWidth(kTemp, t) <= room ? kTemp : kTempSmall;
        textRight(g, f, kMidR, kTempBase, t);
        snprintf(t, sizeof t, "%s \xC2\xB7 %d\xC2\xB0 tot %d\xC2\xB0", d.place, (int)lroundf(w->min), (int)lroundf(w->max));
        text(g, kSmall, kMidX, kPlaceBase, t);
    }
    snprintf(t, sizeof t, "bijgewerkt: %02d:%02d", d.hour, d.minute);
    text(g, kSmall, kMidX, kUpdatedBase, t);

    // Internet badge last: it covers the date line.
    const Badge b = badgeFor(d.wan);
    if (b != Badge::None) {
        char msg[48];
        badgeText(b, d.wan1Name, d.wan2Name, msg, sizeof msg);
        const bool outlined = b == Badge::BackupDown;
        const uint16_t fg = outlined ? kBlack : kWhite, bg = outlined ? kWhite : kBlack;
        g.fillRect(kBadgeX, kBadgeY, kBadgeW, kBadgeH, bg);
        if (outlined)
            for (int i = 0; i < 3; i++) g.drawRect(kBadgeX + i, kBadgeY + i, kBadgeW - 2 * i, kBadgeH - 2 * i, kBlack);
        // Warning triangle with an exclamation mark.
        const int tx = kBadgeX + 24, ty = kBadgeY + 8;
        for (int row = 0; row < 24; row++) g.drawFastHLine(tx - row * 5 / 8, ty + row, row * 5 / 4 + 1, fg);
        g.fillRect(tx - 1, ty + 8, 3, 9, bg);
        g.fillRect(tx - 1, ty + 19, 3, 3, bg);
        text(g, kDate, kBadgeX + 48, kBadgeY + 29, msg, fg);
    }
}

void drawPrices(Adafruit_GFX &g, const ScreenData &d) {
    const PriceSeries *p = d.prices;
    float max = 0;
    size_t maxIdx = 0;
    if (!p || !priceMax(*p, max, maxIdx)) {
        dashedHLine(g, kPrX, kMaxLineY, kPrR - kPrX);
        textCentre(g, kSmall, (kPrX + kPrR) / 2, kNoPricesBase - 10, "Energieprijzen");
        textCentre(g, kSmall, (kPrX + kPrR) / 2, kNoPricesBase + 12, "niet beschikbaar");
        return;
    }
    float min = 0, lowest = max;
    for (size_t i = 0; i < p->count; i++) {
        if (!p->points[i].valid) continue;
        if (p->points[i].price < min) min = p->points[i].price;
        if (p->points[i].price < lowest) lowest = p->points[i].price;
    }
    const float top = max > 0 ? max : 0.01f;
    float range = top - min;
    if (range <= 0) range = 0.01f;
    const int chartH = kChartBottom - kChartTop;
    auto yFor = [&](float v) { return kChartBottom - (int)((v - min) / range * chartH); };
    const int zeroY = yFor(0);
    const int cur = currentIndex(*p, d.nowUtc);

    // Hour labels every 4 hours on whole local hours, across the whole window.
    const int64_t start = priceStartUtc(*p);
    for (int q = 0; q < (int)kMaxPrices; q++) {
        const int64_t local = start + (int64_t)q * 900 + d.utcOffsetSec;
        const int minuteOfDay = (int)(((local % 86400) + 86400) % 86400 / 60);
        if (minuteOfDay % 240 != 0) continue;
        char hh[8];
        snprintf(hh, sizeof hh, "%d:00", minuteOfDay / 60);
        const int cx = kChartX + q * kSlot + kBarW / 2;
        const int w = textWidth(kHours, hh);
        int x = cx - w / 2;
        if (x < kPrX) x = kPrX;
        if (x + w > kPrR) x = kPrR - w;
        text(g, kHours, x, kHourBase, hh);
    }
    // Bars by time: an hourly interval (PT60M or EnergyZero) covers 4 slots.
    int endSlot = 0;
    for (size_t i = 0; i < p->count; i++) {
        const PricePoint &pt = p->points[i];
        const int s0 = priceSlot(*p, i);
        int n = priceSlots(*p, i);
        if (s0 + n > endSlot) endSlot = s0 + n;
        if (!pt.valid || s0 >= (int)kMaxPrices) continue;
        if (s0 + n > (int)kMaxPrices) n = (int)kMaxPrices - s0;
        const int y = yFor(pt.price);
        const int y0 = y < zeroY ? y : zeroY, h = y < zeroY ? zeroY - y : y - zeroY + 1;
        // Current interval: solid bar. Past: checkered bar. Upcoming: a dot at
        // the price (2x2 per slot, so an hourly price reads as a short dash).
        const bool upcoming = cur >= 0 ? (int)i > cur : s0 * 900 + priceStartUtc(*p) > d.nowUtc;
        for (int k = 0; k < n; k++) {
            const int x = kChartX + (s0 + k) * kSlot;
            if ((int)i == cur) g.fillRect(x, y0, kBarW, h, kBlack);
            else if (upcoming) g.fillRect(x, y > kChartTop ? y - 1 : y, kBarW, 2, kBlack);
            else checkerRect(g, x, y0, kBarW, h);
        }
    }
    if (endSlot <= (int)kMaxPrices - 16) {
        const char *msg = "nog niet bekend";
        const int x0 = kChartX + endSlot * kSlot, room = kChartW - endSlot * kSlot;
        if (textWidth(kDay, msg) <= room) text(g, kDay, x0 + (room - textWidth(kDay, msg)) / 2, zeroY - 10, msg);
    }
    if (min < 0) g.drawFastHLine(kChartX, zeroY, kChartW - (kSlot - kBarW), kBlack);
    dashedHLine(g, kPrX, kMaxLineY, kPrR - kPrX);

    char a[24], b[24], label[56];
    if (cur >= 0 && p->points[cur].valid) {
        formatEuro(p->points[cur].price, a, sizeof a);
        text(g, kNow, kPrX, kNowBase, a);
    } else {
        text(g, kNow, kPrX, kNowBase, "\xE2\x82\xAC \xE2\x80\x93");
    }
    formatEuro(lowest, a, sizeof a);
    formatEuro(max, b, sizeof b);
    snprintf(label, sizeof label, "%s \xE2\x80\x93 %s", a, b);
    text(g, kSmall, kPrX, kRangeBase, label);
}

} // namespace detail

void renderHome(Adafruit_GFX &g, const ScreenData &d) {
    g.fillScreen(kWhite);
    g.drawFastVLine(kAgendaRight, kLineTop, kLineBottom - kLineTop, kBlack);
    g.drawFastVLine(kMiddleRight, kLineTop, kLineBottom - kLineTop, kBlack);
    detail::drawAgenda(g, d);
    detail::drawPrices(g, d);
    detail::drawMiddle(g, d); // last: its badge may cover the date line
}

void renderMessage(Adafruit_GFX &g, const char *title, const char *detail) {
    g.fillScreen(kWhite);
    textCentre(g, kNow, kWidth / 2, 128, title);
    if (detail && *detail) textCentre(g, kSmall, kWidth / 2, 166, detail);
}

} // namespace crow
