#include "fetch.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <stdio.h>
#include <time.h>

#include "http_fetch.h"

namespace home {

Fetcher::Fetcher(const FetchConfig &cfg, SavedState &st) : cfg_(cfg), st_(st) {}

void Fetcher::restoreAgenda() {
    home::restoreAgenda(st_, a_);
    agenda_ = &a_;
}

void Fetcher::saveAgenda(Ymd today) { st_.eventCount = trimAgenda(*agenda_, today, st_.events, kSavedEvents); }

// Returns true when this year's calendar was fetched. `complete` is false when
// next year's part failed (then the pickups already known for it are kept).
bool Fetcher::waste(Ymd today, bool &complete) {
    complete = true;
    char postcode[16];
    snprintf(postcode, sizeof postcode, "%s", cfg_.rd4Postcode);
    for (char *p = postcode; *p; p++)
        if (*p == ' ') *p = '+';

    JsonDocument filter;
    filter["success"] = true;
    filter["data"]["items"][0][0]["type"] = true;
    filter["data"]["items"][0][0]["date"] = true;

    Agenda *next = agenda_ == &a_ ? &b_ : &a_;
    next->clear();
    // From December on, January's pickups are in next year's calendar.
    const int years = today.m == 12 ? 2 : 1;
    for (int i = 0; i < years; i++) {
        char url[256];
        snprintf(url, sizeof url,
                 "https://data.rd4.nl/api/v1/waste-calendar?postal_code=%s&house_number=%s"
                 "&house_number_extension=%s&year=%d",
                 postcode, cfg_.rd4HouseNumber, cfg_.rd4HouseExt, today.y + i);
        JsonDocument doc;
        char err[64];
        bool ok = httpGetJson(url, nullptr, doc, &filter, err, sizeof err);
        if (!ok) Serial.printf("[afval] %d failed: %s\n", today.y + i, err);
        else if (!(ok = parseRd4(doc.as<JsonVariantConst>(), *next)))
            Serial.printf("[afval] %d: no calendar in response\n", today.y + i);
        if (!ok) {
            if (i == 0) return false;
            // Next year's calendar may not be published yet, or this was a hiccup:
            // keep what we already knew about it, and try again later.
            carryOverYear(*agenda_, *next, today.y + i);
            complete = false;
        }
    }
    agenda_ = next;
    Serial.printf("[afval] ok: %u pickups\n", (unsigned)agenda_->count);
    return true;
}

// Today's min/max (daily[0]); the icon from the next cfg_.iconHours hours.
// forecast_hours starts with the hour already under way, so ask for one more to
// still cover a full 4 hours ahead; forecast_days=2 lets them run past midnight.
bool Fetcher::weather() {
    char url[320];
    snprintf(url, sizeof url,
             "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
             "&current=temperature_2m,weather_code"
             "&hourly=weather_code&forecast_hours=%d"
             "&daily=weather_code,temperature_2m_max,temperature_2m_min"
             "&timezone=Europe%%2FAmsterdam&forecast_days=2",
             cfg_.lat, cfg_.lon, cfg_.iconHours + 1);
    JsonDocument doc;
    char err[64];
    Weather w;
    if (!httpGetJson(url, nullptr, doc, nullptr, err, sizeof err)) {
        Serial.printf("[weer] failed: %s\n", err);
        return false;
    }
    if (!parseWeather(doc.as<JsonVariantConst>(), w)) {
        Serial.println("[weer] failed: unexpected response");
        return false;
    }
    st_.weather = w;
    Serial.printf("[weer] ok: %.1f C\n", st_.weather.now);
    return true;
}

// EnergyZero hourly market prices, from the hour under way, for the fallback.
bool Fetcher::energyZero(int64_t nowUtc, PriceSeries &ez) {
    time_t from = (time_t)(nowUtc - nowUtc % 3600), till = from + (kPriceHours + 1) * 3600;
    struct tm a, b;
    gmtime_r(&from, &a);
    gmtime_r(&till, &b);
    char url[256];
    snprintf(url, sizeof url,
             "https://api.energyzero.nl/v1/energyprices?fromDate=%04d-%02d-%02dT%02d:00:00.000Z"
             "&tillDate=%04d-%02d-%02dT%02d:00:00.000Z&interval=4&usageType=1&inclBtw=false",
             a.tm_year + 1900, a.tm_mon + 1, a.tm_mday, a.tm_hour, b.tm_year + 1900, b.tm_mon + 1, b.tm_mday,
             b.tm_hour);
    JsonDocument doc;
    char err[64];
    // EnergyZero refuses HTTP/1.0 with 426 Upgrade Required; its reply is ~2 KB.
    if (!httpGetJson(url, nullptr, doc, nullptr, err, sizeof err, true)) {
        Serial.printf("[prijzen] EnergyZero failed: %s\n", err);
        return false;
    }
    return parseEnergyZero(doc.as<JsonVariantConst>(), st_.costs, ez);
}

// dynamisch-tarief.nl first; whatever it lacks of the next kPriceHours hours comes from
// EnergyZero. It is asked again every quarter, so its own prices replace the
// fallback as soon as it has them.
bool Fetcher::prices(int64_t nowUtc) {
    PriceSeries p;
    {
        JsonDocument doc;
        char err[64];
        char url[96];
        snprintf(url, sizeof url, "https://www.dynamisch-tarief.nl/api/stroom/kwartierprijzen?uren=%d", kPriceHours);
        if (!httpGetJson(url, nullptr, doc, nullptr, err, sizeof err)) {
            Serial.printf("[prijzen] failed: %s\n", err);
        } else if (!parsePrices(doc.as<JsonVariantConst>(), p)) {
            Serial.println("[prijzen] failed: unexpected response");
        } else {
            learnCosts(doc.as<JsonVariantConst>(), st_.costs);
        }
    }
    size_t own = p.count;
    if (own < kMaxPrices) {
        PriceSeries ez;
        if (energyZero(nowUtc, ez)) fillPriceGap(p, ez, nowUtc);
    }
    if (p.count == 0) return false;
    st_.prices = p;
    Serial.printf("[prijzen] ok: %u intervals, %u from EnergyZero\n", (unsigned)own,
                  (unsigned)(st_.prices.count - own));
    return true;
}

bool Fetcher::wan(bool wifiUp) {
    char url[128];
    snprintf(url, sizeof url, "https://%s/proxy/network/api/s/default/stat/health", cfg_.unifiHost);
    JsonDocument filter;
    filter["data"][0]["subsystem"] = true;
    filter["data"][0]["uptime_stats"]["WAN"]["alerting_monitors"][0]["health"] = true;
    filter["data"][0]["uptime_stats"]["WAN2"]["alerting_monitors"][0]["health"] = true;
    JsonDocument doc;
    char err[64] = "";
    WanStatus w;
    bool ok = httpGetJson(url, cfg_.unifiApiKey, doc, &filter, err, sizeof err) &&
              parseWanHealth(doc.as<JsonVariantConst>(), w);
    if (!ok) {
        if (!err[0]) snprintf(err, sizeof err, "no wan data in response");
        // One missed check could be a hiccup; two in a row (one per wake) is not. A drop
        // of the board's own WiFi says nothing about the router, so it doesn't count.
        if (wifiUp && ++st_.wanFailures >= 2) st_.wan.reachable = false;
        Serial.printf("[router] failed (%d in a row): %s\n", st_.wanFailures, err);
        return false;
    }
    st_.wanFailures = 0;
    st_.wan = w;
    return true;
}

} // namespace home
