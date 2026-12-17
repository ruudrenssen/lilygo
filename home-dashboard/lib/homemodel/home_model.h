// Plain data model for the home dashboard, plus the code that fills it from
// the JSON the data sources send. No Arduino or display code in here, so it
// can be unit tested on the host (pio test -e native).
#pragma once

#include <ArduinoJson.h>
#include <stddef.h>
#include <stdint.h>

namespace home {

// ---------------------------------------------------------------- dates

struct Ymd {
    int y = 1970, m = 1, d = 1;
    // Explicit constructors so {y, m, d} also works under the Arduino core's C++11
    // (where default member initialisers make a struct a non-aggregate).
    Ymd() = default;
    Ymd(int year, int month, int day) : y(year), m(month), d(day) {}
};

int32_t daysFromCivil(Ymd);       // days since 1970-01-01
Ymd civilFromDays(int32_t days);
int weekday(Ymd);                 // 0 = Maandag ... 6 = Zondag
bool parseYmd(const char *s, Ymd &out); // "YYYY-MM-DD"
inline bool sameDay(Ymd a, Ymd b) { return a.y == b.y && a.m == b.m && a.d == b.d; }

// "Vandaag", "Morgen", the weekday for 2..6 days ahead, else "Woensdag 23 dec".
void dayHeading(Ymd day, Ymd today, char *buf, size_t len);
void shortDate(Ymd, char *buf, size_t len);  // "12 dec"
const char *weekdayName(int wd);             // "Maandag"
// "€ 0,25" (UTF-8), "-€ 0,03" for negative prices.
void formatEuro(float euro, char *buf, size_t len);
// "YYYY-MM-DDTHH:MM[:SS](+HH:MM|-HH:MM|Z)" to seconds since the epoch (UTC).
bool parseIsoUtc(const char *s, int64_t &epochUtc);

// ---------------------------------------------------------------- agenda

enum class EventKind { Waste }; // birthdays later

struct Event {
    Ymd day;
    EventKind kind = EventKind::Waste;
    char label[24] = "";
};

constexpr size_t kMaxEvents = 320; // two years of RD4 pickups

struct Agenda {
    Event events[kMaxEvents];
    size_t count = 0;
    void clear() { count = 0; }
};

// Dutch name for an RD4 waste type; unknown types are returned as given.
const char *wasteLabel(const char *rd4Type);
// Appends the pickups from an RD4 waste-calendar response and keeps the agenda
// sorted by day. Returns false if the response is not a successful calendar.
bool parseRd4(JsonVariantConst doc, Agenda &into);

constexpr size_t kMaxItemsPerDay = 4;

struct AgendaDay {
    Ymd day;
    const Event *items[kMaxItemsPerDay] = {};
    size_t itemCount = 0;
};

// Copies the events of `year` from `from` into `into` (kept sorted). Used when
// next year's calendar could not be fetched, so already known pickups stay.
void carryOverYear(const Agenda &from, Agenda &into, int year);

// The next days with events, starting today (or tomorrow from 18:00 on).
size_t selectDays(const Agenda &, Ymd today, int hour, AgendaDay *out, size_t maxDays);

// A pickup day is drawn in a black box from kHighlightFromHour the evening
// before (when the bin goes out) until kHighlightUntilHour on the day itself.
constexpr int kHighlightFromHour = 18, kHighlightUntilHour = 13;
bool highlightDay(Ymd day, Ymd today, int hour);

// ---------------------------------------------------------------- prices

struct PricePoint {
    int64_t fromUtc = 0, tillUtc = 0; // seconds since the epoch
    float price = 0;                  // all-in EUR/kWh
    bool valid = false;               // false when the source sent null
};

constexpr int kPriceHours = 16;                  // hours on the price chart
constexpr size_t kMaxPrices = kPriceHours * 4; // quarters

struct PriceSeries {
    PricePoint points[kMaxPrices];
    size_t count = 0;
    bool fallback = false; // part of it comes from EnergyZero
};

// What turns a bare market price (EUR/kWh, excl. VAT) into the all-in price
// dynamisch-tarief.nl shows. Defaults match its prices of Dec 2026; learnCosts()
// keeps them up to date from each good response.
struct PriceCosts {
    float energyTax = 0.0927f; // energy tax + surcharges, excl. VAT
    float markup = 0.02118f;   // supplier markup, incl. VAT
    float vat = 1.21f;
};
float allIn(const PriceCosts &, float marketExVat);
// Reads the costs from the first dynamisch-tarief item that has
// market_price, price_excl_markup and supplier_markup. False when none has.
bool learnCosts(JsonVariantConst doc, PriceCosts &);
// api.energyzero.nl/v1/energyprices (interval=4, inclBtw=false): hourly market
// prices, turned into all-in prices with `costs`.
bool parseEnergyZero(JsonVariantConst doc, const PriceCosts &costs, PriceSeries &out);
// Appends the EnergyZero hours that come after the end of `p` (or that are still
// under way at `nowUtc` when `p` is empty), up to kPriceHours from the start of
// the chart. Sets p.fallback when it added any. Returns how many it added.
size_t fillPriceGap(PriceSeries &p, const PriceSeries &ez, int64_t nowUtc);

// dynamisch-tarief.nl kwartierprijzen. Returns false only for a wrong shape;
// an empty list is a valid (empty) series.
bool parsePrices(JsonVariantConst doc, PriceSeries &out);
// Index of the interval containing `nowUtc` (from <= now < till), or -1.
int currentIndex(const PriceSeries &, int64_t nowUtc);
// Highest valid price. False when there is none.
bool priceMax(const PriceSeries &, float &max, size_t &idx);
// The chart is laid out in quarter-hour slots from the first interval's start,
// so hourly (PT60M) intervals and gaps land at their real time.
int64_t priceStartUtc(const PriceSeries &);
int priceSlot(const PriceSeries &, size_t i);  // first slot of interval i
int priceSlots(const PriceSeries &, size_t i); // slots it covers, at least 1

// ---------------------------------------------------------------- weather

enum class WeatherIcon { Zon, HalfBewolkt, Bewolkt, Mist, Motregen, Regen, Sneeuw, Onweer, Onbekend };

WeatherIcon iconForWmo(int code);

struct Weather {
    bool valid = false;
    float now = 0, min = 0, max = 0; // degrees C
    WeatherIcon icon = WeatherIcon::Onbekend;
};

// Open-Meteo forecast: temperature from `current`, icon/min/max from daily[0].
// Open-Meteo forecast. Temperatures are today's; the icon is the most severe
// `hourly.weather_code` (the next hours), or `daily.weather_code` without it.
bool parseWeather(JsonVariantConst doc, Weather &out);

// ---------------------------------------------------------------- internet

enum class LineState { Up, Down, Unknown };

struct WanStatus {
    bool reachable = false; // the gateway answered with a usable health report
    LineState wan1 = LineState::Unknown; // WAN  = main line (Odido)
    LineState wan2 = LineState::Unknown; // WAN2 = backup line (KPN)
};

// UniFi stat/health. A line is Down when its uptime_stats entry is missing, its
// alerting_monitors list is empty or missing, or any monitor's health is not
// "good". Availability percentages (24 h averages) are ignored. Returns false
// (and reachable = false) if there is no "wan" subsystem.
bool parseWanHealth(JsonVariantConst doc, WanStatus &out);

enum class Badge { None, BackupDown, MainDown, BothDown, RouterUnreachable };

Badge badgeFor(const WanStatus &);
// "" for None, "KPN offline", "Odido offline, via KPN", "Geen internet",
// "Router onbereikbaar".
void badgeText(Badge, const char *wan1Name, const char *wan2Name, char *buf, size_t len);

// ---------------------------------------------------------------- freshness

enum class Source { Waste, Weather, Prices, Wan };
constexpr size_t kSourceCount = 4;

struct Freshness {
    int64_t lastOkUtc[kSourceCount] = {0, 0, 0, 0}; // 0 = never
};

int64_t staleAfter(Source);   // seconds: 2 days, 2 h, 30 min, 3 min
bool isStale(const Freshness &, Source, int64_t nowUtc);
// Changes at midnight and at 18:00 (agenda switch).
int32_t screenKey(Ymd today, int hour);

} // namespace home
