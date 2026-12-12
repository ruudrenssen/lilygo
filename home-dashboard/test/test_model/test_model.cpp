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

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_fixtures_load);
    return UNITY_END();
}
