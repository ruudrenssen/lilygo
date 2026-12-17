#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unity.h>

#include "home_model.h"

using namespace home;

void setUp() {}
void tearDown() {}

// test/fixtures/, found next to this file's folder.
static std::string fixturePath(const char *name) {
    std::string here = __FILE__;
    size_t cut = here.rfind("test_model/");
    std::string dir = cut == std::string::npos ? "test/" : here.substr(0, cut);
    return dir + "fixtures/" + name;
}

static bool loadFixture(const char *name, JsonDocument &doc) {
    std::string path = fixturePath(name);
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    std::string text;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
    fclose(f);
    return !deserializeJson(doc, text);
}

static JsonDocument parse(const char *json) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    TEST_ASSERT_FALSE_MESSAGE(err, err.c_str());
    return doc;
}

// ---------------------------------------------------------------- fixtures

void test_fixtures_load() {
    const char *names[] = {"rd4_2026.json", "rd4_2027.json", "weather.json", "prices.json",
                           "unifi_health.json", "unifi_health_kpn_down.json", "energyzero.json"};
    for (const char *n : names) {
        JsonDocument doc;
        TEST_ASSERT_TRUE_MESSAGE(loadFixture(n, doc), n);
    }
}


// ---------------------------------------------------------------- dates

static std::string heading(Ymd day, Ymd today) {
    char buf[40];
    dayHeading(day, today, buf, sizeof buf);
    return buf;
}

void test_day_heading() {
    Ymd today{2026, 12, 12}; // Saturday
    TEST_ASSERT_EQUAL_STRING("Vandaag", heading({2026, 12, 12}, today).c_str());
    TEST_ASSERT_EQUAL_STRING("Morgen", heading({2026, 12, 13}, today).c_str());
    TEST_ASSERT_EQUAL_STRING("Woensdag", heading({2026, 12, 16}, today).c_str());
    TEST_ASSERT_EQUAL_STRING("Vrijdag", heading({2026, 12, 18}, today).c_str());
    TEST_ASSERT_EQUAL_STRING("Zaterdag 19 dec", heading({2026, 12, 19}, today).c_str());
    TEST_ASSERT_EQUAL_STRING("Woensdag 23 dec", heading({2026, 12, 23}, today).c_str());
    TEST_ASSERT_EQUAL_STRING("Morgen", heading({2027, 1, 1}, {2026, 12, 31}).c_str());
}

void test_civil_days_roundtrip() {
    Ymd a{2026, 12, 31};
    Ymd b = civilFromDays(daysFromCivil(a) + 1);
    TEST_ASSERT_EQUAL_INT(2027, b.y);
    TEST_ASSERT_EQUAL_INT(1, b.m);
    TEST_ASSERT_EQUAL_INT(1, b.d);
    TEST_ASSERT_EQUAL_INT(5, weekday({2026, 12, 12})); // Zaterdag
    TEST_ASSERT_EQUAL_INT(0, weekday({2026, 12, 14})); // Maandag
    Ymd p;
    TEST_ASSERT_TRUE(parseYmd("2026-03-05", p));
    TEST_ASSERT_EQUAL_INT(3, p.m);
    TEST_ASSERT_FALSE(parseYmd("05-03-2026", p));
    TEST_ASSERT_FALSE(parseYmd("", p));
}

void test_short_date() {
    char buf[16];
    shortDate({2026, 3, 5}, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("5 mrt", buf);
    shortDate({2026, 12, 12}, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("12 dec", buf);
}

void test_format_euro() {
    char buf[24];
    formatEuro(0.254f, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("\xE2\x82\xAC" "0,25", buf);
    formatEuro(0.0f, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("\xE2\x82\xAC" "0,00", buf);
    formatEuro(-0.031f, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("-\xE2\x82\xAC" "0,03", buf);
    formatEuro(-0.001f, buf, sizeof buf); // rounds to zero: no minus sign
    TEST_ASSERT_EQUAL_STRING("\xE2\x82\xAC" "0,00", buf);
}

void test_parse_iso_utc() {
    int64_t t = 0;
    TEST_ASSERT_TRUE(parseIsoUtc("2026-10-25T02:15:00+02:00", t));
    TEST_ASSERT_EQUAL_INT64(1792887300LL, t);
    TEST_ASSERT_TRUE(parseIsoUtc("2026-10-25T02:15:00+01:00", t));
    TEST_ASSERT_EQUAL_INT64(1792890900LL, t);
    TEST_ASSERT_TRUE(parseIsoUtc("2026-10-25T00:15:00Z", t));
    TEST_ASSERT_EQUAL_INT64(1792887300LL, t);
    TEST_ASSERT_FALSE(parseIsoUtc("garbage", t));
    TEST_ASSERT_FALSE(parseIsoUtc(nullptr, t));
}

// ---------------------------------------------------------------- waste / agenda

void test_parse_rd4_fixture() {
    JsonDocument doc;
    TEST_ASSERT_TRUE(loadFixture("rd4_2026.json", doc));
    static Agenda a;
    a.clear();
    TEST_ASSERT_TRUE(parseRd4(doc.as<JsonVariantConst>(), a));
    TEST_ASSERT_TRUE(a.count > 0);
    for (size_t i = 0; i < a.count; i++) {
        TEST_ASSERT_TRUE(strlen(a.events[i].label) > 0);
        TEST_ASSERT_NULL_MESSAGE(strchr(a.events[i].label, '_'), a.events[i].label); // every real type mapped
        if (i) TEST_ASSERT_TRUE(daysFromCivil(a.events[i - 1].day) <= daysFromCivil(a.events[i].day));
    }
    // Appending next year keeps the order.
    size_t before = a.count;
    TEST_ASSERT_TRUE(loadFixture("rd4_2027.json", doc));
    TEST_ASSERT_TRUE(parseRd4(doc.as<JsonVariantConst>(), a));
    TEST_ASSERT_TRUE(a.count > before);
    TEST_ASSERT_EQUAL_INT(2027, a.events[a.count - 1].day.y);
}

void test_waste_labels() {
    TEST_ASSERT_EQUAL_STRING("Restafval", wasteLabel("residual"));
    TEST_ASSERT_EQUAL_STRING("Restafval", wasteLabel("residual_waste")); // as RD4 sends it (Dec 2026)
    TEST_ASSERT_EQUAL_STRING("Snoeiafval", wasteLabel("pruning_waste"));
    TEST_ASSERT_EQUAL_STRING("GFT", wasteLabel("gft"));
    TEST_ASSERT_EQUAL_STRING("Papier", wasteLabel("paper"));
    TEST_ASSERT_EQUAL_STRING("PMD", wasteLabel("pmd"));
    TEST_ASSERT_EQUAL_STRING("Snoeiafval", wasteLabel("pruning"));
    TEST_ASSERT_EQUAL_STRING("BEST-tas", wasteLabel("best_bag"));
    TEST_ASSERT_EQUAL_STRING("Kerstbomen", wasteLabel("christmas_trees"));
    TEST_ASSERT_EQUAL_STRING("sloop", wasteLabel("sloop"));
}

void test_parse_rd4_failure() {
    static Agenda a;
    a.clear();
    auto doc = parse(R"({"success":false})");
    TEST_ASSERT_FALSE(parseRd4(doc.as<JsonVariantConst>(), a));
    TEST_ASSERT_EQUAL_size_t(0, a.count);
}

static void addEvent(Agenda &a, Ymd d, const char *label) {
    Event &e = a.events[a.count++];
    e.day = d;
    e.kind = EventKind::Waste;
    snprintf(e.label, sizeof e.label, "%s", label);
}

void test_select_days() {
    static Agenda a;
    a.clear();
    addEvent(a, {2026, 12, 12}, "GFT");
    addEvent(a, {2026, 12, 16}, "Restafval");
    addEvent(a, {2026, 12, 16}, "PMD");
    addEvent(a, {2026, 12, 19}, "Papier");
    AgendaDay days[5];

    size_t n = selectDays(a, {2026, 12, 12}, 10, days, 5);
    TEST_ASSERT_EQUAL_size_t(3, n);
    TEST_ASSERT_EQUAL_INT(12, days[0].day.d);
    TEST_ASSERT_EQUAL_INT(16, days[1].day.d);
    TEST_ASSERT_EQUAL_size_t(2, days[1].itemCount);
    TEST_ASSERT_EQUAL_STRING("PMD", days[1].items[1]->label);

    n = selectDays(a, {2026, 12, 12}, 17, days, 5);
    TEST_ASSERT_EQUAL_INT(12, days[0].day.d); // still today at 17:59
    n = selectDays(a, {2026, 12, 12}, 18, days, 5);
    TEST_ASSERT_EQUAL_size_t(2, n);
    TEST_ASSERT_EQUAL_INT(16, days[0].day.d); // from 18:00 today is gone

    n = selectDays(a, {2026, 12, 12}, 10, days, 2); // maxDays respected
    TEST_ASSERT_EQUAL_size_t(2, n);
}

void test_highlight_day() {
    const Ymd pickup{2026, 12, 16}; // Wednesday
    TEST_ASSERT_FALSE(highlightDay(pickup, {2026, 12, 15}, 17)); // Tuesday 17:59
    TEST_ASSERT_TRUE(highlightDay(pickup, {2026, 12, 15}, 18));  // Tuesday 18:00
    TEST_ASSERT_TRUE(highlightDay(pickup, {2026, 12, 15}, 23));
    TEST_ASSERT_TRUE(highlightDay(pickup, {2026, 12, 16}, 0));
    TEST_ASSERT_TRUE(highlightDay(pickup, {2026, 12, 16}, 12)); // Wednesday 12:59
    TEST_ASSERT_FALSE(highlightDay(pickup, {2026, 12, 16}, 13)); // Wednesday 13:00
    TEST_ASSERT_FALSE(highlightDay(pickup, {2026, 12, 16}, 17));
    TEST_ASSERT_FALSE(highlightDay(pickup, {2026, 12, 14}, 20)); // two days before
    TEST_ASSERT_TRUE(highlightDay({2027, 1, 1}, {2026, 12, 31}, 19)); // across the year
}

void test_select_days_year_rollover() {
    static Agenda a;
    a.clear();
    addEvent(a, {2026, 12, 1}, "GFT"); // in the past
    addEvent(a, {2027, 1, 2}, "Restafval");
    AgendaDay days[5];
    size_t n = selectDays(a, {2026, 12, 30}, 9, days, 5);
    TEST_ASSERT_EQUAL_size_t(1, n);
    TEST_ASSERT_EQUAL_INT(2027, days[0].day.y);
}

void test_carry_over_year() {
    static Agenda old, next;
    old.clear();
    next.clear();
    addEvent(old, {2026, 12, 29}, "GFT");
    addEvent(old, {2027, 1, 2}, "Restafval");
    addEvent(old, {2027, 1, 5}, "PMD");
    addEvent(next, {2026, 12, 30}, "Papier"); // freshly fetched this year
    carryOverYear(old, next, 2027);
    TEST_ASSERT_EQUAL_size_t(3, next.count);
    TEST_ASSERT_EQUAL_INT(30, next.events[0].day.d);
    TEST_ASSERT_EQUAL_INT(2027, next.events[1].day.y);
    TEST_ASSERT_EQUAL_STRING("PMD", next.events[2].label);
}

// ---------------------------------------------------------------- prices

void test_parse_prices_fixture() {
    JsonDocument doc;
    TEST_ASSERT_TRUE(loadFixture("prices.json", doc));
    PriceSeries p;
    TEST_ASSERT_TRUE(parsePrices(doc.as<JsonVariantConst>(), p));
    TEST_ASSERT_TRUE(p.count > 0 && p.count <= kMaxPrices);
    TEST_ASSERT_TRUE(p.points[0].valid);
    TEST_ASSERT_TRUE(p.points[0].tillUtc > p.points[0].fromUtc);
}

void test_prices_with_null() {
    auto doc = parse(R"({"resolution":"PT15M","prices":[
        {"from":"2026-12-12T20:00:00+01:00","till":"2026-12-12T20:15:00+01:00","price":0.20},
        {"from":"2026-12-12T20:15:00+01:00","till":"2026-12-12T20:30:00+01:00","price":null},
        {"from":"2026-12-12T20:30:00+01:00","till":"2026-12-12T20:45:00+01:00","price":0.31}]})");
    PriceSeries p;
    TEST_ASSERT_TRUE(parsePrices(doc.as<JsonVariantConst>(), p));
    TEST_ASSERT_EQUAL_size_t(3, p.count);
    TEST_ASSERT_FALSE(p.points[1].valid);
    float max = 0;
    size_t idx = 99;
    TEST_ASSERT_TRUE(priceMax(p, max, idx));
    TEST_ASSERT_EQUAL_FLOAT(0.31f, max);
    TEST_ASSERT_EQUAL_size_t(2, idx);
}

void test_prices_empty() {
    auto doc = parse(R"({"resolution":"PT15M","source":"none","prices":[]})");
    PriceSeries p;
    TEST_ASSERT_TRUE(parsePrices(doc.as<JsonVariantConst>(), p));
    TEST_ASSERT_EQUAL_size_t(0, p.count);
    TEST_ASSERT_EQUAL_INT(-1, currentIndex(p, 1797000000LL));
    float max;
    size_t idx;
    TEST_ASSERT_FALSE(priceMax(p, max, idx));
    auto bad = parse(R"({"error":"x"})");
    TEST_ASSERT_FALSE(parsePrices(bad.as<JsonVariantConst>(), p));
}

void test_prices_hourly_fallback() {
    auto doc = parse(R"({"resolution":"PT60M","prices":[
        {"from":"2026-12-12T20:00:00+01:00","till":"2026-12-12T21:00:00+01:00","price":0.2},
        {"from":"2026-12-12T21:00:00+01:00","till":"2026-12-12T22:00:00+01:00","price":0.3}]})");
    PriceSeries p;
    TEST_ASSERT_TRUE(parsePrices(doc.as<JsonVariantConst>(), p));
    int64_t t;
    parseIsoUtc("2026-12-12T21:30:00+01:00", t);
    TEST_ASSERT_EQUAL_INT(1, currentIndex(p, t));
    parseIsoUtc("2026-12-12T22:00:00+01:00", t); // end is exclusive
    TEST_ASSERT_EQUAL_INT(-1, currentIndex(p, t));
}

void test_price_slots_follow_time() {
    // Hourly fallback: each hour covers 4 quarter slots, so the hours still fill the chart.
    auto doc = parse(R"({"resolution":"PT60M","prices":[
        {"from":"2026-12-13T18:00:00+01:00","till":"2026-12-13T19:00:00+01:00","price":0.2},
        {"from":"2026-12-13T19:00:00+01:00","till":"2026-12-13T20:00:00+01:00","price":0.3},
        {"from":"2026-12-13T21:00:00+01:00","till":"2026-12-13T21:15:00+01:00","price":0.3}]})");
    PriceSeries p;
    TEST_ASSERT_TRUE(parsePrices(doc.as<JsonVariantConst>(), p));
    TEST_ASSERT_EQUAL_INT(0, priceSlot(p, 0));
    TEST_ASSERT_EQUAL_INT(4, priceSlots(p, 0));
    TEST_ASSERT_EQUAL_INT(4, priceSlot(p, 1));
    TEST_ASSERT_EQUAL_INT(12, priceSlot(p, 2)); // a gap keeps its place
    TEST_ASSERT_EQUAL_INT(1, priceSlots(p, 2));
    int64_t start;
    parseIsoUtc("2026-12-13T18:00:00+01:00", start);
    TEST_ASSERT_EQUAL_INT64(start, priceStartUtc(p));
}

void test_learn_costs_from_dynamisch_tarief() {
    JsonDocument doc;
    TEST_ASSERT_TRUE(loadFixture("prices.json", doc));
    PriceCosts c;
    TEST_ASSERT_TRUE(learnCosts(doc.as<JsonVariantConst>(), c));
    // First item: market 0.17742, excl. markup 0.32678, markup 0.02118.
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.32678f / 1.21f - 0.17742f, c.energyTax);
    TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.02118f, c.markup);
    TEST_ASSERT_FLOAT_WITHIN(0.0002f, 0.34796f, allIn(c, 0.17742f));
}

void test_energyzero_fills_the_gap() {
    JsonDocument doc;
    TEST_ASSERT_TRUE(loadFixture("energyzero.json", doc));
    PriceCosts c; // config defaults
    PriceSeries ez;
    TEST_ASSERT_TRUE(parseEnergyZero(doc.as<JsonVariantConst>(), c, ez));
    TEST_ASSERT_EQUAL_UINT(24, ez.count);
    TEST_ASSERT_EQUAL_INT64(3600, ez.points[0].tillUtc - ez.points[0].fromUtc);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, allIn(c, 0.130052507f), ez.points[0].price);

    // Empty main source at 01:21 local: the whole 16 hours come from EnergyZero,
    // starting with the hour under way.
    int64_t now, start;
    parseIsoUtc("2026-12-15T01:21:00+01:00", now);
    parseIsoUtc("2026-12-15T01:00:00+01:00", start);
    PriceSeries p;
    TEST_ASSERT_EQUAL_UINT(kPriceHours, fillPriceGap(p, ez, now));
    TEST_ASSERT_TRUE(p.fallback);
    TEST_ASSERT_EQUAL_INT64(start, p.points[0].fromUtc);
    TEST_ASSERT_EQUAL_INT(0, currentIndex(p, now));

    // Main source has quarters until 03:00: EnergyZero only adds the hours after it.
    PriceSeries q;
    int64_t t;
    parseIsoUtc("2026-12-15T01:15:00+01:00", t);
    for (int i = 0; i < 7; i++) {
        q.points[i].fromUtc = t + i * 900;
        q.points[i].tillUtc = t + (i + 1) * 900;
        q.points[i].price = 0.3f;
        q.points[i].valid = true;
    }
    q.count = 7; // 01:15 .. 03:00
    TEST_ASSERT_EQUAL_UINT(14, fillPriceGap(q, ez, now)); // 03:00 .. 17:00, within 16 h of 01:15
    TEST_ASSERT_EQUAL_INT64(t + 7 * 900, q.points[7].fromUtc);
    TEST_ASSERT_TRUE(q.fallback);

    // A full main series needs nothing.
    PriceSeries full;
    for (int i = 0; i < (int)kMaxPrices; i++) {
        full.points[i].fromUtc = t + i * 900;
        full.points[i].tillUtc = t + (i + 1) * 900;
        full.points[i].valid = true;
    }
    full.count = kMaxPrices;
    TEST_ASSERT_EQUAL_UINT(0, fillPriceGap(full, ez, now));
    TEST_ASSERT_FALSE(full.fallback);
}

void test_prices_dst_night() {
    // 25 Oct 2026: 02:45 summer time and 02:00 winter time are different instants.
    auto doc = parse(R"({"resolution":"PT15M","prices":[
        {"from":"2026-10-25T02:45:00+02:00","till":"2026-10-25T02:00:00+01:00","price":0.1},
        {"from":"2026-10-25T02:00:00+01:00","till":"2026-10-25T02:15:00+01:00","price":0.2}]})");
    PriceSeries p;
    TEST_ASSERT_TRUE(parsePrices(doc.as<JsonVariantConst>(), p));
    int64_t t;
    parseIsoUtc("2026-10-25T00:50:00Z", t);
    TEST_ASSERT_EQUAL_INT(0, currentIndex(p, t));
    parseIsoUtc("2026-10-25T01:05:00Z", t);
    TEST_ASSERT_EQUAL_INT(1, currentIndex(p, t));
}

// ---------------------------------------------------------------- weather

void test_parse_weather_fixture() {
    JsonDocument doc;
    TEST_ASSERT_TRUE(loadFixture("weather.json", doc));
    Weather w;
    TEST_ASSERT_TRUE(parseWeather(doc.as<JsonVariantConst>(), w));
    TEST_ASSERT_TRUE(w.valid);
    TEST_ASSERT_TRUE(w.min <= w.max);
    auto bad = parse(R"({"error":true,"reason":"x"})");
    Weather w2;
    TEST_ASSERT_FALSE(parseWeather(bad.as<JsonVariantConst>(), w2));
    TEST_ASSERT_FALSE(w2.valid);
}

void test_weather_icon_next_hours() {
    // The icon follows the most severe code of the next hours; min/max stay daily.
    auto doc = parse(R"({"current":{"temperature_2m":5.4},
        "hourly":{"weather_code":[1,3,61,2]},
        "daily":{"weather_code":[95],"temperature_2m_min":[2.0],"temperature_2m_max":[8.0]}})");
    Weather w;
    TEST_ASSERT_TRUE(parseWeather(doc.as<JsonVariantConst>(), w));
    TEST_ASSERT_TRUE(w.icon == WeatherIcon::Regen);
    TEST_ASSERT_EQUAL_FLOAT(2.0f, w.min);
    TEST_ASSERT_EQUAL_FLOAT(8.0f, w.max);
    // Without hourly data it falls back to the day's code.
    auto day = parse(R"({"current":{"temperature_2m":5.4},
        "daily":{"weather_code":[95],"temperature_2m_min":[2.0],"temperature_2m_max":[8.0]}})");
    TEST_ASSERT_TRUE(parseWeather(day.as<JsonVariantConst>(), w));
    TEST_ASSERT_TRUE(w.icon == WeatherIcon::Onweer);
}

void test_wmo_icons() {
    TEST_ASSERT_TRUE(iconForWmo(0) == WeatherIcon::Zon);
    TEST_ASSERT_TRUE(iconForWmo(1) == WeatherIcon::HalfBewolkt);
    TEST_ASSERT_TRUE(iconForWmo(2) == WeatherIcon::HalfBewolkt);
    TEST_ASSERT_TRUE(iconForWmo(3) == WeatherIcon::Bewolkt);
    TEST_ASSERT_TRUE(iconForWmo(45) == WeatherIcon::Mist);
    TEST_ASSERT_TRUE(iconForWmo(48) == WeatherIcon::Mist);
    for (int c : {51, 53, 55, 56, 57}) TEST_ASSERT_TRUE(iconForWmo(c) == WeatherIcon::Motregen);
    for (int c : {61, 67, 80, 82}) TEST_ASSERT_TRUE(iconForWmo(c) == WeatherIcon::Regen);
    for (int c : {71, 77, 85, 86}) TEST_ASSERT_TRUE(iconForWmo(c) == WeatherIcon::Sneeuw);
    for (int c : {95, 96, 99}) TEST_ASSERT_TRUE(iconForWmo(c) == WeatherIcon::Onweer);
    TEST_ASSERT_TRUE(iconForWmo(42) == WeatherIcon::Onbekend);
}

// ---------------------------------------------------------------- internet

static std::string badgeString(Badge b) {
    char buf[48];
    badgeText(b, "Odido", "KPN", buf, sizeof buf);
    return buf;
}

void test_wan_both_up() {
    JsonDocument doc;
    TEST_ASSERT_TRUE(loadFixture("unifi_health.json", doc));
    WanStatus w;
    TEST_ASSERT_TRUE(parseWanHealth(doc.as<JsonVariantConst>(), w));
    TEST_ASSERT_TRUE(w.reachable);
    TEST_ASSERT_TRUE(w.wan1 == LineState::Up);
    TEST_ASSERT_TRUE(w.wan2 == LineState::Up); // 33% availability is history, not now
    TEST_ASSERT_TRUE(badgeFor(w) == Badge::None);
    TEST_ASSERT_EQUAL_STRING("", badgeString(Badge::None).c_str());
}

void test_wan_kpn_down() {
    JsonDocument doc;
    TEST_ASSERT_TRUE(loadFixture("unifi_health_kpn_down.json", doc));
    WanStatus w;
    TEST_ASSERT_TRUE(parseWanHealth(doc.as<JsonVariantConst>(), w));
    TEST_ASSERT_TRUE(w.wan1 == LineState::Up);
    TEST_ASSERT_TRUE(w.wan2 == LineState::Down);
    TEST_ASSERT_TRUE(badgeFor(w) == Badge::BackupDown);
    TEST_ASSERT_EQUAL_STRING("KPN offline", badgeString(Badge::BackupDown).c_str());
}

void test_wan_main_down_and_both() {
    auto doc = parse(R"({"data":[{"subsystem":"wan","uptime_stats":{
        "WAN":{"alerting_monitors":[{"health":"good"},{"health":"bad"}]},
        "WAN2":{"alerting_monitors":[{"health":"good"}]}}}]})");
    WanStatus w;
    TEST_ASSERT_TRUE(parseWanHealth(doc.as<JsonVariantConst>(), w));
    TEST_ASSERT_TRUE(w.wan1 == LineState::Down);
    TEST_ASSERT_TRUE(badgeFor(w) == Badge::MainDown);
    TEST_ASSERT_EQUAL_STRING("Odido offline, via KPN", badgeString(Badge::MainDown).c_str());

    auto both = parse(R"({"data":[{"subsystem":"wan","uptime_stats":{
        "WAN":{"alerting_monitors":[{"health":"bad"}]}}}]})"); // WAN2 missing = down
    TEST_ASSERT_TRUE(parseWanHealth(both.as<JsonVariantConst>(), w));
    TEST_ASSERT_TRUE(w.wan2 == LineState::Down);
    TEST_ASSERT_TRUE(badgeFor(w) == Badge::BothDown);
    TEST_ASSERT_EQUAL_STRING("Geen internet", badgeString(Badge::BothDown).c_str());
}

void test_wan_unreachable_and_bad_shape() {
    WanStatus w; // never fetched / gateway did not answer
    w.reachable = false;
    TEST_ASSERT_TRUE(badgeFor(w) == Badge::RouterUnreachable);
    TEST_ASSERT_EQUAL_STRING("Router onbereikbaar", badgeString(Badge::RouterUnreachable).c_str());

    auto doc = parse(R"({"data":[{"subsystem":"lan","status":"ok"}]})");
    TEST_ASSERT_FALSE(parseWanHealth(doc.as<JsonVariantConst>(), w));
    TEST_ASSERT_FALSE(w.reachable);
    auto err = parse(R"({"meta":{"rc":"error","msg":"api.err.LoginRequired"},"data":[]})");
    TEST_ASSERT_FALSE(parseWanHealth(err.as<JsonVariantConst>(), w));
    TEST_ASSERT_TRUE(badgeFor(w) == Badge::RouterUnreachable);
}

// ---------------------------------------------------------------- freshness

void test_staleness() {
    Freshness f;
    const int64_t now = 1797000000LL;
    TEST_ASSERT_TRUE(isStale(f, Source::Weather, now)); // never fetched
    f.lastOkUtc[(int)Source::Weather] = now - (2 * 3600 + 60);
    TEST_ASSERT_TRUE(isStale(f, Source::Weather, now));
    f.lastOkUtc[(int)Source::Weather] = now - (3600 + 59 * 60);
    TEST_ASSERT_FALSE(isStale(f, Source::Weather, now));
    TEST_ASSERT_EQUAL_INT64(2 * 86400, staleAfter(Source::Waste));
    TEST_ASSERT_EQUAL_INT64(30 * 60, staleAfter(Source::Prices));
    TEST_ASSERT_EQUAL_INT64(5 * 60, staleAfter(Source::Wan));
}

void test_screen_key() {
    Ymd d{2026, 12, 12};
    TEST_ASSERT_EQUAL_INT32(screenKey(d, 10), screenKey(d, 17));
    TEST_ASSERT_NOT_EQUAL(screenKey(d, 17), screenKey(d, 18));
    TEST_ASSERT_NOT_EQUAL(screenKey(d, 23), screenKey({2026, 12, 13}, 0));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_fixtures_load);
    RUN_TEST(test_day_heading);
    RUN_TEST(test_civil_days_roundtrip);
    RUN_TEST(test_short_date);
    RUN_TEST(test_format_euro);
    RUN_TEST(test_parse_iso_utc);
    RUN_TEST(test_parse_rd4_fixture);
    RUN_TEST(test_waste_labels);
    RUN_TEST(test_parse_rd4_failure);
    RUN_TEST(test_select_days);
    RUN_TEST(test_highlight_day);
    RUN_TEST(test_select_days_year_rollover);
    RUN_TEST(test_carry_over_year);
    RUN_TEST(test_parse_prices_fixture);
    RUN_TEST(test_prices_with_null);
    RUN_TEST(test_prices_empty);
    RUN_TEST(test_prices_hourly_fallback);
    RUN_TEST(test_prices_dst_night);
    RUN_TEST(test_price_slots_follow_time);
    RUN_TEST(test_learn_costs_from_dynamisch_tarief);
    RUN_TEST(test_energyzero_fills_the_gap);
    RUN_TEST(test_parse_weather_fixture);
    RUN_TEST(test_weather_icon_next_hours);
    RUN_TEST(test_wmo_icons);
    RUN_TEST(test_wan_both_up);
    RUN_TEST(test_wan_kpn_down);
    RUN_TEST(test_wan_main_down_and_both);
    RUN_TEST(test_wan_unreachable_and_bad_shape);
    RUN_TEST(test_staleness);
    RUN_TEST(test_screen_key);
    return UNITY_END();
}
