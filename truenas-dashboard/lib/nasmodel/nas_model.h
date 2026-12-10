// Plain data model for what the dashboard shows, plus the code that fills it
// from TrueNAS JSON-RPC results. No Arduino or display code in here, so it can
// be unit tested on the host (pio test -e native).
#pragma once

#include <ArduinoJson.h>
#include <stddef.h>
#include <stdint.h>

namespace nas {

constexpr size_t kMaxPools = 4;
constexpr size_t kMaxAlerts = 10;

struct Pool {
    char name[32] = "";
    char status[16] = "";   // ONLINE, DEGRADED, FAULTED, ...
    bool healthy = false;
    uint64_t size = 0;      // bytes
    uint64_t allocated = 0; // bytes
    uint64_t free = 0;      // bytes
    char scan[40] = "";     // e.g. "SCRUB 42%" while a scrub/resilver runs
};

struct Alert {
    char level[12] = "";    // INFO, NOTICE, WARNING, ERROR, CRITICAL, ALERT, EMERGENCY
    char text[200] = "";    // ASCII-only, HTML stripped
    int rank = 0;           // severityRank(level)
};

struct Snapshot {
    // system.info
    char hostname[48] = "";
    char version[48] = "";
    double uptimeSeconds = 0;
    float load[3] = {0, 0, 0};
    uint64_t physmem = 0;
    int cores = 0;

    // pool.query
    Pool pools[kMaxPools];
    size_t poolCount = 0;
    size_t poolTotal = 0;   // may exceed kMaxPools

    // alert.list (non-dismissed only, most severe first)
    Alert alerts[kMaxAlerts];
    size_t alertCount = 0;
    size_t alertTotal = 0;
    size_t alertsCritical = 0; // ERROR and worse
    size_t alertsWarning = 0;
    size_t alertsInfo = 0;     // INFO + NOTICE

    // reporting.realtime (optional; zero/NaN when not received)
    bool haveRealtime = false;
    float cpuPercent = 0;
    float cpuTemp = -1;        // < 0 means unknown
    uint64_t memTotal = 0;
    uint64_t memAvailable = 0;
    uint64_t arcSize = 0;
    char netIf[16] = "";
    double netRx = 0;          // bytes/s
    double netTx = 0;          // bytes/s
};

// --- parsing (each returns false if the shape was not what we expected) ---
bool parseSystemInfo(JsonVariantConst result, Snapshot &out);
bool parsePools(JsonVariantConst result, Snapshot &out);
bool parseAlerts(JsonVariantConst result, Snapshot &out);
// `fields` is the payload of a reporting.realtime collection_update.
bool parseRealtime(JsonVariantConst fields, Snapshot &out);

// --- helpers ---
int severityRank(const char *level);            // higher = worse, 0 = unknown
void formatBytes(uint64_t bytes, char *buf, size_t len);   // "3.4 TiB"
void formatRate(double bytesPerSec, char *buf, size_t len); // "1.2 MB/s"
void formatUptime(double seconds, char *buf, size_t len);   // "12d 4h", "3h 12m"
// Copies `in` to `out`, dropping HTML tags and replacing non-ASCII characters
// (the bundled e-paper fonts only cover ASCII). Collapses whitespace.
void sanitizeText(const char *in, char *out, size_t len);
float percent(uint64_t part, uint64_t whole);

} // namespace nas
