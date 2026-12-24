#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "epd_driver.h"
#include "fonts/cond12b.h"
#include "fonts/cond12l.h"
#include "fonts/cond13b.h"
#include "fonts/cond17b.h"
#include "fonts/cond18b.h"
#include "fonts/cond23b.h"
#include "fonts/cond29b.h"
#include "fonts/digits116.h"
#include "fonts/digits70.h"
#include "fonts/text16.h"
#include "fonts/text16b.h"
#include "fonts/text28.h"
#include "weather_icons.h"

namespace ui {

namespace {

using namespace home;

// 4-bit gray levels: 0 = black, 15 = white.
constexpr uint8_t kBlack = 0, kDark = 5, kMid = 9, kWhite = 15;

inline uint8_t c8(uint8_t level4) { return (uint8_t)(level4 * 17); }

// Roboto Condensed for the dashboard, Roboto for messages and the badge.
const GFXfont *const kLight = &Cond12l;      // agenda days, bijgewerkt, min/max, price range
const GFXfont *const kFirstDay = &Cond12b;   // the first agenda day
const GFXfont *const kHours = &Cond13b;      // chart hours
const GFXfont *const kPlace = &Cond17b;      // "Kerkrade", "Energieprijzen niet beschikbaar"
const GFXfont *const kMonth = &Cond18b;      // "DECEMBER"
const GFXfont *const kItem = &Cond23b;       // agenda items
const GFXfont *const kNow = &Cond29b;        // current price
const GFXfont *const kTemp = &Digits70;      // digits, '-', ' ' and the degree sign only
const GFXfont *const kDay = &Digits116;      // same
const GFXfont *const kBody = &Text16;
const GFXfont *const kBodyBold = &Text16b;
const GFXfont *const kLarge = &Text28;

// Layout, measured from Rudy's design (15 Dec 2026), in panel pixels.
// Left column: agenda, one day per 100 px row; the coming pickup is a black box
// from 18:00 the evening before until 13:00 on the day (home::highlightDay).
constexpr int kAgendaX = 17, kAgendaRight = 233, kAgendaFirstHeading = 52, kAgendaPitch = 100;
constexpr int kAgendaItemOffset = 49, kAgendaDividerOffset = 65, kAgendaRows = 5;
// Date, centred.
constexpr int kDateCx = 399, kDayBaseline = 244, kMonthBaseline = 333;
// Weather.
constexpr int kWeatherCx = 722, kWeatherCy = 136;
constexpr int kPlaceX = 591, kPlaceBaseline = 333, kMinMaxBaseline = 373;
constexpr int kTempRight = 924, kTempBaseline = 374;
// Price chart: one 8 px slot per quarter, kPriceHours hours; prices on its left.
constexpr int kChartX = 405, kChartTop = 418, kChartBottom = 510, kSlot = 8, kBarW = 4;
constexpr int kChartW = kSlot * (int)kMaxPrices;
constexpr int kMaxLineX = 249, kMaxLineRight = 934, kMaxLineY = 417, kHourBaseline = 534;
constexpr int kPriceX = 250, kRangeBaseline = 451, kNowBaseline = 510;
// Without prices: the max line stays, with a note under it.
constexpr int kNoPricesBaseline = 495;
// Internet badge: top of the right side; it may cover the date or the weather.
constexpr int kRightX = 346, kBadgeY = 16, kBadgeH = 46;
// Battery icon, top right: body kBatteryW x kBatteryH plus a 5 px terminal.
constexpr int kBatteryW = 72, kBatteryH = 36, kBatteryX = 944 - 5 - kBatteryW, kBatteryY = kBadgeY + (kBadgeH - kBatteryH) / 2;
// "bijgewerkt", centred under the month.
constexpr int kStatusBaseline = 373;
// Battery measurement (t5-pro-meter build only).
constexpr int kNotesTop = 420, kNotesBaseline = 440, kNotesPitch = 23;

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
    for (int i = 0; i < len; i += 4) epd_fill_rect(x + i, y, i + 2 <= len ? 2 : len - i, 1, c8(level), fb);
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

// Joins a day's pickups on one line. When they don't fit, only the first one,
// and returns how many were left out (drawn small as "+2").
size_t agendaLine(const AgendaDay &day, char *buf, size_t len) {
    buf[0] = 0;
    for (size_t k = 0; k < day.itemCount; k++) {
        char candidate[160];
        snprintf(candidate, sizeof candidate, "%s%s%s", buf, k ? ", " : "", day.items[k]->label);
        if (textWidth(kItem, candidate) > kAgendaRight - kAgendaX && k > 0) {
            snprintf(buf, len, "%s", day.items[0]->label);
            return day.itemCount - 1;
        }
        snprintf(buf, len, "%s", candidate);
    }
    return 0;
}

void drawAgenda(uint8_t *fb, const ScreenData &d) {
    AgendaDay days[kAgendaRows];
    size_t n = d.agenda ? selectDays(*d.agenda, d.today, d.hour, days, kAgendaRows) : 0;
    if (n == 0) {
        text(fb, kFirstDay, kAgendaX, kAgendaFirstHeading, "AFVALKALENDER");
        text(fb, kItem, kAgendaX, kAgendaFirstHeading + kAgendaItemOffset, "Geen ophaaldagen", kDark);
        return;
    }
    for (size_t i = 0; i < n; i++) {
        const AgendaDay &day = days[i];
        const int hb = kAgendaFirstHeading + kAgendaPitch * (int)i;
        const bool boxed = highlightDay(day.day, d.today, d.hour);
        const uint8_t fg = boxed ? kWhite : kBlack, bg = boxed ? kBlack : kWhite;
        if (boxed) epd_fill_rect(0, hb - kAgendaFirstHeading, kAgendaRight, kAgendaDividerOffset + kAgendaFirstHeading + 1, c8(kBlack), fb);
        char heading[40], line[160];
        dayHeading(day.day, d.today, heading, sizeof heading);
        upper(heading);
        const size_t more = agendaLine(day, line, sizeof line);
        text(fb, i == 0 ? kFirstDay : kLight, kAgendaX, hb, heading, fg, bg);
        const int end = text(fb, kItem, kAgendaX, hb + kAgendaItemOffset, line, fg, bg);
        if (more) {
            char extra[8];
            snprintf(extra, sizeof extra, "+%u", (unsigned)more);
            text(fb, kHours, end + 6, hb + kAgendaItemOffset, extra, fg, bg);
        }
        if (i + 1 < n && !boxed) epd_fill_rect(kAgendaX, hb + kAgendaDividerOffset, kAgendaRight - kAgendaX, 1, c8(kBlack), fb);
    }
}

void drawDate(uint8_t *fb, const ScreenData &d) {
    char day[8], month[16];
    snprintf(day, sizeof day, "%d", d.today.d);
    snprintf(month, sizeof month, "%s", kMonths[(d.today.m + 11) % 12]);
    upper(month);
    text(fb, kDay, kDateCx - textWidth(kDay, day) / 2, kDayBaseline, day);
    text(fb, kMonth, kDateCx - textWidth(kMonth, month) / 2, kMonthBaseline, month);
}

void drawWeather(uint8_t *fb, const ScreenData &d) {
    const Weather *w = d.weather;
    text(fb, kPlace, kPlaceX, kPlaceBaseline, d.place);
    if (!w || !w->valid) {
        text(fb, kLight, kPlaceX, kMinMaxBaseline, "Geen weerdata", kDark);
        return;
    }
    weatherIcon(fb, w->icon, kWeatherCx, kWeatherCy);
    char t[40];
    snprintf(t, sizeof t, "%d\xC2\xB0 tot %d\xC2\xB0", (int)lroundf(w->min), (int)lroundf(w->max));
    text(fb, kLight, kPlaceX, kMinMaxBaseline, t);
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
        dashedHLine(fb, kMaxLineX, kMaxLineY, kMaxLineRight - kMaxLineX, kBlack);
        text(fb, kPlace, (kMaxLineX + kMaxLineRight) / 2 - textWidth(kPlace, msg) / 2, kNoPricesBaseline, msg);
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
        if (textWidth(kLight, msg) <= room)
            text(fb, kLight, x0 + (room - textWidth(kLight, msg)) / 2, zeroY - 12, msg, kDark);
    }
    // A zero line only when some prices are negative; otherwise the bars stand on their own.
    if (min < 0) epd_fill_rect(kChartX, zeroY, kChartW - (kSlot - kBarW), 1, c8(kBlack), fb);
    dashedHLine(fb, kMaxLineX, kMaxLineY, kMaxLineRight - kMaxLineX, kBlack);

    char a[24], b[24], label[56];
    formatEuro(lowest, a, sizeof a);
    formatEuro(max, b, sizeof b);
    snprintf(label, sizeof label, "%s \xE2\x80\x93 %s", a, b);
    text(fb, kLight, kPriceX, kRangeBaseline, label);
    if (cur >= 0 && p->points[cur].valid) {
        formatEuro(p->points[cur].price, a, sizeof a);
        text(fb, kNow, kPriceX, kNowBaseline, a);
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

// A lightning bolt around (0, 0), 12 x 20 px at scale 1.
// `scale` 1 = 20 px high.
bool inBolt(int x, int y, float scale) {
    static const int px[] = {-1, 6, 3, 7, -3, -1, -5};
    static const int py[] = {-10, -10, -3, -3, 10, 2, 2};
    const float fx = (x + 0.5f) / scale, fy = (y + 0.5f) / scale; // pixel centre
    bool in = false;
    for (int i = 0, j = 6; i < 7; j = i++)
        if ((py[i] > fy) != (py[j] > fy) && fx < (float)(px[j] - px[i]) * (fy - py[i]) / (py[j] - py[i]) + px[i])
            in = !in;
    return in;
}

// Battery icon in the top-right corner: outline with a terminal on the right,
// filled to the level; a bolt while charging; "!" in the last few percent.
void drawBattery(uint8_t *fb, const home::BatteryView &b) {
    using home::BatteryState;
    if (b.state == BatteryState::None || b.state == BatteryState::Empty) return;
    const int x = kBatteryX, y = kBatteryY, w = kBatteryW, h = kBatteryH;
    for (int i = 0; i < 3; i++) epd_draw_rect(x + i, y + i, w - 2 * i, h - 2 * i, c8(kBlack), fb);
    epd_fill_rect(x + w, y + (h - 14) / 2, 5, 14, c8(kBlack), fb);

    // Fill area: inside the outline with a 2 px gap.
    const int fx = x + 5, fy = y + 5, fw = w - 10, fh = h - 10;
    const int cx = x + w / 2, cy = y + h / 2;
    if (b.state == BatteryState::Low) {
        epd_fill_rect(cx - 3, fy, 6, fh - 8, c8(kBlack), fb);
        epd_fill_rect(cx - 3, fy + fh - 5, 6, 5, c8(kBlack), fb);
        return;
    }
    const int pct = b.state == BatteryState::Full ? 100 : (b.percent < 0 ? 0 : b.percent > 100 ? 100 : b.percent);
    int filled = (fw * pct + 50) / 100;
    if (pct > home::kLowPercent && filled < 2) filled = 2;
    if (filled > 0) epd_fill_rect(fx, fy, filled, fh, c8(kBlack), fb);

    if (b.state == BatteryState::Charging) {
        // Lightning bolt: black, with a 1 px white rim so it reads on the fill too.
        const float sc = (fh + 2) / 20.0f;
        auto at = [&](int px, int py) { return inBolt(px - cx, py - cy, sc); };
        for (int py = fy - 2; py < fy + fh + 2; py++)
            for (int px = cx - fh; px <= cx + fh; px++) {
                if (at(px, py)) epd_draw_pixel(px, py, c8(kBlack), fb);
                else if (at(px - 1, py) || at(px + 1, py) || at(px, py - 1) || at(px, py + 1) ||
                         at(px - 2, py) || at(px + 2, py))
                    epd_draw_pixel(px, py, c8(kWhite), fb);
            }
    }
}

// "bijgewerkt: 01:46", centred under the month. Nothing else goes there (Rudy).
void drawStatus(uint8_t *fb, const ScreenData &d) {
    char line[32];
    snprintf(line, sizeof line, "bijgewerkt: %s", d.updated);
    text(fb, kLight, kDateCx - textWidth(kLight, line) / 2, kStatusBaseline, line);
}

} // namespace

void renderHome(uint8_t *fb, const ScreenData &d) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    drawAgenda(fb, d);
    drawDate(fb, d);
    drawWeather(fb, d);
    drawPrices(fb, d);
    drawStatus(fb, d);
    drawBattery(fb, d.battery);
    drawBadge(fb, d); // last: it may cover the date or the weather
}

void drawNotes(uint8_t *fb, const char (*lines)[32], int count) {
    epd_fill_rect(0, kNotesTop, kAgendaRight + 1, EPD_HEIGHT - kNotesTop, c8(kWhite), fb);
    for (int i = 0; i < count; i++) text(fb, kLight, kAgendaX, kNotesBaseline + i * kNotesPitch, lines[i]);
}

void renderMessage(uint8_t *fb, const char *title, const char *detail) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    text(fb, kLarge, (EPD_WIDTH - textWidth(kLarge, title)) / 2, 250, title);
    if (detail && *detail) text(fb, kBody, (EPD_WIDTH - textWidth(kBody, detail)) / 2, 310, detail, kDark);
}

} // namespace ui
