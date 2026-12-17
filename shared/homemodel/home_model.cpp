#include "home_model.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace home {

namespace {
const char *const kWeekdays[] = {"Maandag", "Dinsdag", "Woensdag", "Donderdag",
                                 "Vrijdag", "Zaterdag", "Zondag"};
const char *const kMonths[] = {"jan", "feb", "mrt", "apr", "mei", "jun",
                               "jul", "aug", "sep", "okt", "nov", "dec"};

bool digits(const char *s, int n, int &out) {
    out = 0;
    for (int i = 0; i < n; i++) {
        if (s[i] < '0' || s[i] > '9') return false;
        out = out * 10 + (s[i] - '0');
    }
    return true;
}
} // namespace

// Howard Hinnant's days_from_civil / civil_from_days.
int32_t daysFromCivil(Ymd v) {
    int y = v.y - (v.m <= 2);
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (v.m + (v.m > 2 ? -3 : 9)) + 2) / 5 + v.d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int32_t)doe - 719468;
}

Ymd civilFromDays(int32_t z) {
    z += 719468;
    int32_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int y = (int)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    Ymd r;
    r.d = (int)(doy - (153 * mp + 2) / 5 + 1);
    r.m = (int)(mp < 10 ? mp + 3 : mp - 9);
    r.y = y + (r.m <= 2);
    return r;
}

int weekday(Ymd v) {
    // 1970-01-01 was a Thursday (3 when Monday = 0).
    int32_t w = (daysFromCivil(v) + 3) % 7;
    return w < 0 ? w + 7 : (int)w;
}

const char *weekdayName(int wd) { return (wd >= 0 && wd < 7) ? kWeekdays[wd] : "?"; }

bool parseYmd(const char *s, Ymd &out) {
    if (!s || strlen(s) < 10 || s[4] != '-' || s[7] != '-') return false;
    Ymd r;
    if (!digits(s, 4, r.y) || !digits(s + 5, 2, r.m) || !digits(s + 8, 2, r.d)) return false;
    if (r.m < 1 || r.m > 12 || r.d < 1 || r.d > 31) return false;
    out = r;
    return true;
}

void shortDate(Ymd v, char *buf, size_t len) {
    snprintf(buf, len, "%d %s", v.d, (v.m >= 1 && v.m <= 12) ? kMonths[v.m - 1] : "?");
}

void dayHeading(Ymd day, Ymd today, char *buf, size_t len) {
    int32_t ahead = daysFromCivil(day) - daysFromCivil(today);
    if (ahead == 0) snprintf(buf, len, "Vandaag");
    else if (ahead == 1) snprintf(buf, len, "Morgen");
    else if (ahead >= 2 && ahead <= 6) snprintf(buf, len, "%s", weekdayName(weekday(day)));
    else {
        char date[16];
        shortDate(day, date, sizeof date);
        snprintf(buf, len, "%s %s", weekdayName(weekday(day)), date);
    }
}

void formatEuro(float euro, char *buf, size_t len) {
    long cents = lroundf(euro * 100.0f);
    const char *sign = cents < 0 ? "-" : "";
    if (cents < 0) cents = -cents;
    snprintf(buf, len, "%s\xE2\x82\xAC%ld,%02ld", sign, cents / 100, cents % 100);
}

bool parseIsoUtc(const char *s, int64_t &epochUtc) {
    if (!s) return false;
    Ymd day;
    if (!parseYmd(s, day) || (s[10] != 'T' && s[10] != ' ')) return false;
    int hh, mm, ss = 0;
    const char *p = s + 11;
    if (!digits(p, 2, hh) || p[2] != ':' || !digits(p + 3, 2, mm)) return false;
    p += 5;
    if (*p == ':') {
        if (!digits(p + 1, 2, ss)) return false;
        p += 3;
        if (*p == '.') { // fractional seconds: skip
            p++;
            while (*p >= '0' && *p <= '9') p++;
        }
    }
    int offset = 0;
    if (*p == 'Z') {
        offset = 0;
    } else if (*p == '+' || *p == '-') {
        int oh, om;
        if (!digits(p + 1, 2, oh) || p[3] != ':' || !digits(p + 4, 2, om)) return false;
        offset = (oh * 60 + om) * 60 * (*p == '-' ? -1 : 1);
    } else {
        return false; // no offset: ambiguous local time
    }
    epochUtc = (int64_t)daysFromCivil(day) * 86400 + hh * 3600 + mm * 60 + ss - offset;
    return true;
}

// ---------------------------------------------------------------- agenda

const char *wasteLabel(const char *t) {
    static const struct { const char *type, *label; } kLabels[] = {
        {"residual_waste", "Restafval"}, {"residual", "Restafval"},
        {"pruning_waste", "Snoeiafval"}, {"pruning", "Snoeiafval"},
        {"gft", "GFT"},                  {"paper", "Papier"},
        {"pmd", "PMD"},                  {"best_bag", "BEST-tas"},
        {"christmas_trees", "Kerstbomen"},
    };
    if (!t) return "";
    for (const auto &l : kLabels)
        if (strcmp(t, l.type) == 0) return l.label;
    return t;
}

bool parseRd4(JsonVariantConst doc, Agenda &into) {
    if (!doc["success"].as<bool>()) return false;
    JsonArrayConst groups = doc["data"]["items"];
    if (groups.isNull()) return false;
    for (JsonArrayConst group : groups) {
        for (JsonObjectConst item : group) {
            if (into.count >= kMaxEvents) break;
            Ymd day;
            const char *type = item["type"];
            if (!type || !parseYmd(item["date"] | "", day)) continue;
            Event &e = into.events[into.count++];
            e.day = day;
            e.kind = EventKind::Waste;
            snprintf(e.label, sizeof e.label, "%s", wasteLabel(type));
        }
    }
    std::stable_sort(into.events, into.events + into.count, [](const Event &a, const Event &b) {
        return daysFromCivil(a.day) < daysFromCivil(b.day);
    });
    return true;
}

void carryOverYear(const Agenda &from, Agenda &into, int year) {
    for (size_t i = 0; i < from.count && into.count < kMaxEvents; i++)
        if (from.events[i].day.y == year) into.events[into.count++] = from.events[i];
    std::stable_sort(into.events, into.events + into.count, [](const Event &a, const Event &b) {
        return daysFromCivil(a.day) < daysFromCivil(b.day);
    });
}

size_t selectDays(const Agenda &a, Ymd today, int hour, AgendaDay *out, size_t maxDays) {
    int32_t first = daysFromCivil(today) + (hour >= 18 ? 1 : 0);
    size_t n = 0;
    for (size_t i = 0; i < a.count; i++) {
        const Event &e = a.events[i];
        if (daysFromCivil(e.day) < first) continue;
        if (n == 0 || !sameDay(out[n - 1].day, e.day)) {
            if (n == maxDays) break;
            out[n] = AgendaDay();
            out[n].day = e.day;
            n++;
        }
        AgendaDay &d = out[n - 1];
        if (d.itemCount < kMaxItemsPerDay) d.items[d.itemCount++] = &e;
    }
    return n;
}

bool highlightDay(Ymd day, Ymd today, int hour) {
    const int32_t ahead = daysFromCivil(day) - daysFromCivil(today);
    return (ahead == 0 && hour < kHighlightUntilHour) || (ahead == 1 && hour >= kHighlightFromHour);
}

// ---------------------------------------------------------------- prices

bool parsePrices(JsonVariantConst doc, PriceSeries &out) {
    JsonArrayConst prices = doc["prices"];
    if (prices.isNull()) return false;
    out.count = 0;
    for (JsonObjectConst item : prices) {
        if (out.count >= kMaxPrices) break;
        PricePoint pt;
        if (!parseIsoUtc(item["from"], pt.fromUtc) || !parseIsoUtc(item["till"], pt.tillUtc)) continue;
        JsonVariantConst price = item["price"];
        pt.valid = price.is<float>();
        pt.price = pt.valid ? price.as<float>() : 0;
        out.points[out.count++] = pt;
    }
    return true;
}

float allIn(const PriceCosts &c, float market) { return (market + c.energyTax) * c.vat + c.markup; }

bool learnCosts(JsonVariantConst doc, PriceCosts &c) {
    for (JsonObjectConst item : doc["prices"].as<JsonArrayConst>()) {
        JsonVariantConst market = item["market_price"], excl = item["price_excl_markup"],
                         markup = item["supplier_markup"];
        if (!market.is<float>() || !excl.is<float>() || !markup.is<float>()) continue;
        c.energyTax = excl.as<float>() / c.vat - market.as<float>();
        c.markup = markup.as<float>();
        return true;
    }
    return false;
}

bool parseEnergyZero(JsonVariantConst doc, const PriceCosts &costs, PriceSeries &out) {
    JsonArrayConst prices = doc["Prices"];
    out = PriceSeries();
    if (prices.isNull()) return false;
    for (JsonObjectConst item : prices) {
        if (out.count >= kMaxPrices) break;
        PricePoint pt;
        if (!parseIsoUtc(item["readingDate"], pt.fromUtc)) continue;
        pt.tillUtc = pt.fromUtc + 3600;
        JsonVariantConst price = item["price"];
        pt.valid = price.is<float>();
        pt.price = pt.valid ? allIn(costs, price.as<float>()) : 0;
        out.points[out.count++] = pt;
    }
    return true;
}

size_t fillPriceGap(PriceSeries &p, const PriceSeries &ez, int64_t nowUtc) {
    p.fallback = false;
    const int64_t quarter = nowUtc - (((nowUtc % 900) + 900) % 900);
    const int64_t windowEnd = (p.count ? p.points[0].fromUtc : quarter) + kPriceHours * 3600;
    int64_t end = 0;
    for (size_t i = 0; i < p.count; i++)
        if (p.points[i].tillUtc > end) end = p.points[i].tillUtc;
    size_t added = 0;
    for (size_t i = 0; i < ez.count && p.count < kMaxPrices; i++) {
        const PricePoint &pt = ez.points[i];
        if (pt.tillUtc > windowEnd) break;
        if (p.count ? pt.fromUtc < end : pt.tillUtc <= nowUtc) continue;
        p.points[p.count++] = pt;
        added++;
    }
    p.fallback = added > 0;
    return added;
}

int currentIndex(const PriceSeries &p, int64_t nowUtc) {
    for (size_t i = 0; i < p.count; i++)
        if (p.points[i].fromUtc <= nowUtc && nowUtc < p.points[i].tillUtc) return (int)i;
    return -1;
}

int64_t priceStartUtc(const PriceSeries &p) {
    if (p.count == 0) return 0;
    const int64_t f = p.points[0].fromUtc;
    return f - (((f % 900) + 900) % 900);
}

int priceSlot(const PriceSeries &p, size_t i) {
    return (int)((p.points[i].fromUtc - priceStartUtc(p)) / 900);
}

int priceSlots(const PriceSeries &p, size_t i) {
    const int n = (int)((p.points[i].tillUtc - p.points[i].fromUtc) / 900);
    return n < 1 ? 1 : n;
}

bool priceMax(const PriceSeries &p, float &max, size_t &idx) {
    bool found = false;
    for (size_t i = 0; i < p.count; i++) {
        if (!p.points[i].valid) continue;
        if (!found || p.points[i].price > max) {
            max = p.points[i].price;
            idx = i;
            found = true;
        }
    }
    return found;
}

// ---------------------------------------------------------------- weather

WeatherIcon iconForWmo(int c) {
    if (c == 0) return WeatherIcon::Zon;
    if (c == 1 || c == 2) return WeatherIcon::HalfBewolkt;
    if (c == 3) return WeatherIcon::Bewolkt;
    if (c == 45 || c == 48) return WeatherIcon::Mist;
    if (c >= 51 && c <= 57) return WeatherIcon::Motregen;
    if ((c >= 61 && c <= 67) || (c >= 80 && c <= 82)) return WeatherIcon::Regen;
    if ((c >= 71 && c <= 77) || c == 85 || c == 86) return WeatherIcon::Sneeuw;
    if (c >= 95 && c <= 99) return WeatherIcon::Onweer;
    return WeatherIcon::Onbekend;
}

bool parseWeather(JsonVariantConst doc, Weather &out) {
    out.valid = false;
    JsonVariantConst now = doc["current"]["temperature_2m"];
    JsonVariantConst code = doc["daily"]["weather_code"][0];
    JsonVariantConst lo = doc["daily"]["temperature_2m_min"][0];
    JsonVariantConst hi = doc["daily"]["temperature_2m_max"][0];
    if (!now.is<float>() || !code.is<int>() || !lo.is<float>() || !hi.is<float>()) return false;
    out.now = now.as<float>();
    out.min = lo.as<float>();
    out.max = hi.as<float>();
    // The icon follows the next hours (most severe code, as WMO day codes do);
    // without hourly data it shows the day's forecast.
    int worst = code.as<int>();
    JsonArrayConst hourly = doc["hourly"]["weather_code"];
    bool any = false;
    for (JsonVariantConst h : hourly) {
        if (!h.is<int>()) continue;
        if (!any || h.as<int>() > worst) worst = h.as<int>();
        any = true;
    }
    out.icon = iconForWmo(worst);
    out.valid = true;
    return true;
}

// ---------------------------------------------------------------- internet

namespace {
LineState lineState(JsonVariantConst line) {
    if (line.isNull()) return LineState::Down;
    JsonArrayConst monitors = line["alerting_monitors"];
    if (monitors.isNull() || monitors.size() == 0) return LineState::Down;
    for (JsonObjectConst m : monitors) {
        const char *health = m["health"];
        if (!health || strcmp(health, "good") != 0) return LineState::Down;
    }
    return LineState::Up;
}
} // namespace

bool parseWanHealth(JsonVariantConst doc, WanStatus &out) {
    out = WanStatus();
    for (JsonObjectConst sub : doc["data"].as<JsonArrayConst>()) {
        const char *name = sub["subsystem"];
        if (!name || strcmp(name, "wan") != 0) continue;
        JsonVariantConst stats = sub["uptime_stats"];
        out.wan1 = lineState(stats["WAN"]);
        out.wan2 = lineState(stats["WAN2"]);
        out.reachable = true;
        return true;
    }
    return false;
}

Badge badgeFor(const WanStatus &w) {
    if (!w.reachable) return Badge::RouterUnreachable;
    bool mainDown = w.wan1 != LineState::Up;
    bool backupDown = w.wan2 != LineState::Up;
    if (mainDown && backupDown) return Badge::BothDown;
    if (mainDown) return Badge::MainDown;
    if (backupDown) return Badge::BackupDown;
    return Badge::None;
}

void badgeText(Badge b, const char *wan1, const char *wan2, char *buf, size_t len) {
    switch (b) {
    case Badge::None: snprintf(buf, len, "%s", ""); break;
    case Badge::BackupDown: snprintf(buf, len, "%s offline", wan2); break;
    case Badge::MainDown: snprintf(buf, len, "%s offline, via %s", wan1, wan2); break;
    case Badge::BothDown: snprintf(buf, len, "Geen internet"); break;
    case Badge::RouterUnreachable: snprintf(buf, len, "Router onbereikbaar"); break;
    }
}

// ---------------------------------------------------------------- freshness

int64_t staleAfter(Source s) {
    switch (s) {
    case Source::Waste: return 2 * 86400;
    case Source::Weather: return 2 * 3600;
    case Source::Prices: return 30 * 60;
    case Source::Wan: return 5 * 60; // polled every 2 minutes
    }
    return 0;
}

bool isStale(const Freshness &f, Source s, int64_t nowUtc) {
    int64_t last = f.lastOkUtc[(int)s];
    return last == 0 || nowUtc - last > staleAfter(s);
}

int32_t screenKey(Ymd today, int hour) { return daysFromCivil(today) * 2 + (hour >= 18 ? 1 : 0); }

} // namespace home
