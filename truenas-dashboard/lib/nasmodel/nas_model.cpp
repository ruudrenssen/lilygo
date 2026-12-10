#include "nas_model.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace nas {

namespace {

void copyStr(char *dst, size_t len, const char *src) {
    if (len == 0) return;
    if (!src) src = "";
    strncpy(dst, src, len - 1);
    dst[len - 1] = '\0';
}

uint64_t asU64(JsonVariantConst v) {
    if (v.is<uint64_t>()) return v.as<uint64_t>();
    if (v.is<double>()) {
        double d = v.as<double>();
        return d > 0 ? (uint64_t)d : 0;
    }
    if (v.is<const char *>()) return strtoull(v.as<const char *>(), nullptr, 10);
    return 0;
}

} // namespace

int severityRank(const char *level) {
    if (!level) return 0;
    static const char *kLevels[] = {"INFO", "NOTICE", "WARNING", "ERROR",
                                    "CRITICAL", "ALERT", "EMERGENCY"};
    for (int i = 0; i < 7; i++) {
        if (strcmp(level, kLevels[i]) == 0) return i + 1;
    }
    return 0;
}

float percent(uint64_t part, uint64_t whole) {
    if (whole == 0) return 0;
    return (float)((double)part * 100.0 / (double)whole);
}

void formatBytes(uint64_t bytes, char *buf, size_t len) {
    static const char *kUnits[] = {"B", "KiB", "MiB", "GiB", "TiB", "PiB"};
    double v = (double)bytes;
    int u = 0;
    while (v >= 1024.0 && u < 5) {
        v /= 1024.0;
        u++;
    }
    if (u == 0) snprintf(buf, len, "%u B", (unsigned)bytes);
    else if (v < 10) snprintf(buf, len, "%.2f %s", v, kUnits[u]);
    else if (v < 100) snprintf(buf, len, "%.1f %s", v, kUnits[u]);
    else snprintf(buf, len, "%.0f %s", v, kUnits[u]);
}

void formatRate(double bps, char *buf, size_t len) {
    static const char *kUnits[] = {"B/s", "KB/s", "MB/s", "GB/s"};
    if (bps < 0) bps = 0;
    int u = 0;
    while (bps >= 1000.0 && u < 3) {
        bps /= 1000.0;
        u++;
    }
    if (u == 0 || bps >= 100) snprintf(buf, len, "%.0f %s", bps, kUnits[u]);
    else snprintf(buf, len, "%.1f %s", bps, kUnits[u]);
}

void formatUptime(double seconds, char *buf, size_t len) {
    if (seconds < 0) seconds = 0;
    unsigned long s = (unsigned long)seconds;
    unsigned long d = s / 86400, h = (s % 86400) / 3600, m = (s % 3600) / 60;
    if (d > 0) snprintf(buf, len, "%lud %luh", d, h);
    else if (h > 0) snprintf(buf, len, "%luh %lum", h, m);
    else snprintf(buf, len, "%lum", m);
}

void sanitizeText(const char *in, char *out, size_t len) {
    if (len == 0) return;
    size_t o = 0;
    bool inTag = false;
    bool lastSpace = true; // trims leading whitespace
    for (const unsigned char *p = (const unsigned char *)(in ? in : ""); *p && o + 1 < len; p++) {
        unsigned char c = *p;
        if (inTag) {
            if (c == '>') inTag = false;
            continue;
        }
        if (c == '<') {
            inTag = true;
            continue;
        }
        if (c >= 0x80) {
            // Skip UTF-8 continuation bytes, emit one placeholder per code point.
            if ((c & 0xC0) == 0x80) continue;
            c = '?';
            // Common punctuation that has an ASCII stand-in.
            if (p[0] == 0xE2 && p[1] == 0x80) {
                if (p[2] == 0x98 || p[2] == 0x99) c = '\'';
                else if (p[2] == 0x9C || p[2] == 0x9D) c = '"';
                else if (p[2] == 0x93 || p[2] == 0x94) c = '-';
            }
        }
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        if (c == ' ') {
            if (lastSpace) continue;
            lastSpace = true;
        } else {
            lastSpace = false;
        }
        out[o++] = (char)c;
    }
    while (o > 0 && out[o - 1] == ' ') o--;
    out[o] = '\0';
}

bool parseSystemInfo(JsonVariantConst r, Snapshot &out) {
    if (!r.is<JsonObjectConst>()) return false;
    copyStr(out.hostname, sizeof(out.hostname), r["hostname"] | "");
    copyStr(out.version, sizeof(out.version), r["version"] | "");
    out.uptimeSeconds = r["uptime_seconds"] | 0.0;
    out.physmem = asU64(r["physmem"]);
    out.cores = r["cores"] | 0;
    JsonArrayConst la = r["loadavg"];
    for (size_t i = 0; i < 3; i++) out.load[i] = la[i] | 0.0f;
    return true;
}

bool parsePools(JsonVariantConst r, Snapshot &out) {
    if (!r.is<JsonArrayConst>()) return false;
    out.poolCount = 0;
    out.poolTotal = 0;
    for (JsonVariantConst p : r.as<JsonArrayConst>()) {
        out.poolTotal++;
        if (out.poolCount >= kMaxPools) continue;
        Pool &dst = out.pools[out.poolCount++];
        dst = Pool();
        copyStr(dst.name, sizeof(dst.name), p["name"] | "?");
        copyStr(dst.status, sizeof(dst.status), p["status"] | "UNKNOWN");
        dst.healthy = p["healthy"] | false;
        dst.size = asU64(p["size"]);
        dst.allocated = asU64(p["allocated"]);
        dst.free = asU64(p["free"]);
        JsonVariantConst scan = p["scan"];
        const char *state = scan["state"] | "";
        if (strcmp(state, "SCANNING") == 0) {
            float pct = scan["percentage"] | 0.0f;
            snprintf(dst.scan, sizeof(dst.scan), "%s %.0f%%", scan["function"] | "SCAN", pct);
        }
    }
    return true;
}

bool parseAlerts(JsonVariantConst r, Snapshot &out) {
    if (!r.is<JsonArrayConst>()) return false;
    out.alertCount = out.alertTotal = 0;
    out.alertsCritical = out.alertsWarning = out.alertsInfo = 0;
    for (JsonVariantConst a : r.as<JsonArrayConst>()) {
        if (a["dismissed"] | false) continue;
        const char *level = a["level"] | "INFO";
        int rank = severityRank(level);
        out.alertTotal++;
        if (rank >= 4) out.alertsCritical++;
        else if (rank == 3) out.alertsWarning++;
        else out.alertsInfo++;

        Alert al;
        copyStr(al.level, sizeof(al.level), level);
        al.rank = rank;
        const char *text = a["formatted"] | (a["text"] | "");
        sanitizeText(text, al.text, sizeof(al.text));

        // Insert sorted by severity (worst first), keeping the top kMaxAlerts.
        size_t pos = out.alertCount;
        while (pos > 0 && out.alerts[pos - 1].rank < rank) pos--;
        if (pos >= kMaxAlerts) continue;
        size_t last = out.alertCount < kMaxAlerts ? out.alertCount : kMaxAlerts - 1;
        for (size_t i = last; i > pos; i--) out.alerts[i] = out.alerts[i - 1];
        out.alerts[pos] = al;
        if (out.alertCount < kMaxAlerts) out.alertCount++;
    }
    return true;
}

bool parseRealtime(JsonVariantConst f, Snapshot &out) {
    if (!f.is<JsonObjectConst>()) return false;

    // cpu: {"cpu": {"usage": 12.3, "temp": 45.0|null}, "cpu0": {...}, ...}
    JsonVariantConst cpu = f["cpu"]["cpu"];
    out.cpuPercent = cpu["usage"] | 0.0f;
    out.cpuTemp = cpu["temp"].is<float>() ? cpu["temp"].as<float>() : -1.0f;

    JsonVariantConst mem = f["memory"];
    out.memTotal = asU64(mem["physical_memory_total"]);
    out.memAvailable = asU64(mem["physical_memory_available"]);
    out.arcSize = asU64(f["memory"]["arc_size"]);
    if (out.arcSize == 0) out.arcSize = asU64(f["zfs"]["arc_size"]);

    // interfaces: {"eno1": {"received_bytes_rate": .., "sent_bytes_rate": ..}, ...}
    // Show the busiest one.
    double best = -1;
    out.netIf[0] = '\0';
    out.netRx = out.netTx = 0;
    for (JsonPairConst kv : f["interfaces"].as<JsonObjectConst>()) {
        double rx = kv.value()["received_bytes_rate"] | 0.0;
        double tx = kv.value()["sent_bytes_rate"] | 0.0;
        if (rx + tx > best) {
            best = rx + tx;
            copyStr(out.netIf, sizeof(out.netIf), kv.key().c_str());
            out.netRx = rx;
            out.netTx = tx;
        }
    }
    out.haveRealtime = true;
    return true;
}

} // namespace nas
