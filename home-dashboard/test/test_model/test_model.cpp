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
                           "unifi_health.json", "unifi_health_kpn_down.json"};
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
    TEST_ASSERT_EQUAL_STRING("\xE2\x82\xAC 0,25", buf);
    formatEuro(0.0f, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("\xE2\x82\xAC 0,00", buf);
    formatEuro(-0.031f, buf, sizeof buf);
    TEST_ASSERT_EQUAL_STRING("-\xE2\x82\xAC 0,03", buf);
    formatEuro(-0.001f, buf, sizeof buf); // rounds to zero: no minus sign
    TEST_ASSERT_EQUAL_STRING("\xE2\x82\xAC 0,00", buf);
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

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_fixtures_load);
    RUN_TEST(test_day_heading);
    RUN_TEST(test_civil_days_roundtrip);
    RUN_TEST(test_short_date);
    RUN_TEST(test_format_euro);
    RUN_TEST(test_parse_iso_utc);
    return UNITY_END();
}
