#include <ArduinoJson.h>
#include <string.h>
#include <unity.h>

#include "nas_model.h"

using namespace nas;

void setUp() {}
void tearDown() {}

static JsonDocument parse(const char *json) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json);
    TEST_ASSERT_FALSE_MESSAGE(err, err.c_str());
    return doc;
}

void test_system_info() {
    auto doc = parse(R"({"hostname":"nas","version":"25.04.2.4","uptime_seconds":93784.5,
        "physmem":34359738368,"cores":8,"loadavg":[0.5,0.75,1.25],
        "boottime":{"$date":1700000000000}})");
    Snapshot s;
    TEST_ASSERT_TRUE(parseSystemInfo(doc.as<JsonVariantConst>(), s));
    TEST_ASSERT_EQUAL_STRING("nas", s.hostname);
    TEST_ASSERT_EQUAL_STRING("25.04.2.4", s.version);
    TEST_ASSERT_EQUAL_UINT64(34359738368ULL, s.physmem);
    TEST_ASSERT_EQUAL_INT(8, s.cores);
    TEST_ASSERT_EQUAL_FLOAT(1.25f, s.load[2]);
}

void test_pools() {
    auto doc = parse(R"([
      {"name":"tank","status":"ONLINE","healthy":true,"size":16000000000000,
       "allocated":4000000000000,"free":12000000000000,
       "scan":{"function":"SCRUB","state":"SCANNING","percentage":42.4}},
      {"name":"fast","status":"DEGRADED","healthy":false,"size":1000,"allocated":900,"free":100,
       "scan":{"function":"SCRUB","state":"FINISHED","percentage":100}}
    ])");
    Snapshot s;
    TEST_ASSERT_TRUE(parsePools(doc.as<JsonVariantConst>(), s));
    TEST_ASSERT_EQUAL(2, s.poolCount);
    TEST_ASSERT_EQUAL_STRING("tank", s.pools[0].name);
    TEST_ASSERT_TRUE(s.pools[0].healthy);
    TEST_ASSERT_EQUAL_UINT64(4000000000000ULL, s.pools[0].allocated);
    TEST_ASSERT_EQUAL_STRING("SCRUB 42%", s.pools[0].scan);
    TEST_ASSERT_EQUAL_STRING("DEGRADED", s.pools[1].status);
    TEST_ASSERT_EQUAL_STRING("", s.pools[1].scan);
}

void test_pools_caps_at_max() {
    JsonDocument doc;
    for (int i = 0; i < 7; i++) doc.add<JsonObject>()["name"] = "p";
    Snapshot s;
    TEST_ASSERT_TRUE(parsePools(doc.as<JsonVariantConst>(), s));
    TEST_ASSERT_EQUAL(kMaxPools, s.poolCount);
    TEST_ASSERT_EQUAL(7, s.poolTotal);
}

void test_alerts_sorted_and_filtered() {
    auto doc = parse(R"([
      {"level":"INFO","formatted":"Update available","dismissed":false},
      {"level":"CRITICAL","formatted":"Pool <b>tank</b> state is DEGRADED","dismissed":false},
      {"level":"WARNING","formatted":"Disk “sda” is hot","dismissed":false},
      {"level":"ERROR","formatted":"gone","dismissed":true}
    ])");
    Snapshot s;
    TEST_ASSERT_TRUE(parseAlerts(doc.as<JsonVariantConst>(), s));
    TEST_ASSERT_EQUAL(3, s.alertTotal);
    TEST_ASSERT_EQUAL(1, s.alertsCritical);
    TEST_ASSERT_EQUAL(1, s.alertsWarning);
    TEST_ASSERT_EQUAL(1, s.alertsInfo);
    TEST_ASSERT_EQUAL_STRING("CRITICAL", s.alerts[0].level);
    TEST_ASSERT_EQUAL_STRING("Pool tank state is DEGRADED", s.alerts[0].text);
    TEST_ASSERT_EQUAL_STRING("Disk \"sda\" is hot", s.alerts[1].text);
    TEST_ASSERT_EQUAL_STRING("INFO", s.alerts[2].level);
}

void test_alerts_keep_worst_when_full() {
    JsonDocument doc;
    for (size_t i = 0; i < kMaxAlerts + 3; i++) {
        JsonObject a = doc.add<JsonObject>();
        a["level"] = "INFO";
        a["formatted"] = "info";
    }
    JsonObject crit = doc.add<JsonObject>();
    crit["level"] = "CRITICAL";
    crit["formatted"] = "boom";
    Snapshot s;
    parseAlerts(doc.as<JsonVariantConst>(), s);
    TEST_ASSERT_EQUAL(kMaxAlerts, s.alertCount);
    TEST_ASSERT_EQUAL(kMaxAlerts + 4, s.alertTotal);
    TEST_ASSERT_EQUAL_STRING("boom", s.alerts[0].text);
}

void test_realtime() {
    auto doc = parse(R"({
      "cpu":{"cpu":{"usage":23.5,"temp":51.0},"cpu0":{"usage":10,"temp":null}},
      "memory":{"physical_memory_total":34359738368,"physical_memory_available":8589934592,
                "arc_size":17179869184},
      "interfaces":{"lo":{"received_bytes_rate":10,"sent_bytes_rate":10},
                    "eno1":{"received_bytes_rate":1250000,"sent_bytes_rate":50000}},
      "disks":{},"zfs":{},"pools":{}
    })");
    Snapshot s;
    TEST_ASSERT_TRUE(parseRealtime(doc.as<JsonVariantConst>(), s));
    TEST_ASSERT_TRUE(s.haveRealtime);
    TEST_ASSERT_EQUAL_FLOAT(23.5f, s.cpuPercent);
    TEST_ASSERT_EQUAL_FLOAT(51.0f, s.cpuTemp);
    TEST_ASSERT_EQUAL_UINT64(8589934592ULL, s.memAvailable);
    TEST_ASSERT_EQUAL_UINT64(17179869184ULL, s.arcSize);
    TEST_ASSERT_EQUAL_STRING("eno1", s.netIf);
}

void test_realtime_null_temp() {
    auto doc = parse(R"({"cpu":{"cpu":{"usage":5,"temp":null}},"memory":{},"interfaces":{}})");
    Snapshot s;
    parseRealtime(doc.as<JsonVariantConst>(), s);
    TEST_ASSERT_TRUE(s.cpuTemp < 0);
}

void test_formatting() {
    char b[32];
    formatBytes(512, b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("512 B", b);
    formatBytes(3ULL * 1024 * 1024 * 1024 * 1024 / 2, b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("1.50 TiB", b);
    formatBytes(250ULL * 1024 * 1024 * 1024, b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("250 GiB", b);
    formatRate(1250000, b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("1.2 MB/s", b);
    formatRate(12, b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("12 B/s", b);
    formatUptime(93784, b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("1d 2h", b);
    formatUptime(3720, b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("1h 2m", b);
    TEST_ASSERT_EQUAL_FLOAT(25.0f, percent(1, 4));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, percent(1, 0));
}

void test_sanitize() {
    char b[16];
    sanitizeText("  a\n\n<br/>b  caf\xC3\xA9 long tail", b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("a b caf? long t", b);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_system_info);
    RUN_TEST(test_pools);
    RUN_TEST(test_pools_caps_at_max);
    RUN_TEST(test_alerts_sorted_and_filtered);
    RUN_TEST(test_alerts_keep_worst_when_full);
    RUN_TEST(test_realtime);
    RUN_TEST(test_realtime_null_temp);
    RUN_TEST(test_formatting);
    RUN_TEST(test_sanitize);
    return UNITY_END();
}
