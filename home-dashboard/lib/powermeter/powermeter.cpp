#include "powermeter.h"

#include <stdio.h>
#include <string.h>

namespace power {

namespace {

constexpr uint32_t kMagic = 0x504D5431; // "PMT1"

uint32_t checksumOf(const Meter &m) {
    Meter copy;
    memcpy(&copy, &m, sizeof copy);
    copy.checksum = 0;
    const uint8_t *p = reinterpret_cast<const uint8_t *>(&copy);
    uint32_t h = 2166136261u; // FNV-1a
    for (size_t i = 0; i < sizeof copy; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

void seal(Meter &m) { m.checksum = checksumOf(m); }

void clear(Meter &m) {
    memset(&m, 0, sizeof m);
    m.magic = kMagic;
}

uint32_t secondsSince(const Meter &m, int64_t nowUtc) {
    return nowUtc > m.since ? (uint32_t)(nowUtc - m.since) : 0;
}

// Charging makes the gauge count down, also when USB came and went between two wakes.
bool stillOnBattery(const Meter &m, const Reading &r) { return r.ok && !r.usb && r.count >= m.lastCount; }

// Tenths, with a Dutch decimal comma.
void tenths(char *out, size_t len, uint32_t value10) {
    snprintf(out, len, "%u,%u", (unsigned)(value10 / 10), (unsigned)(value10 % 10));
}

} // namespace

void restore(Meter &m) {
    if (m.magic == kMagic && m.checksum == checksumOf(m)) return;
    clear(m);
    seal(m);
}

void onWake(Meter &m, const Reading &r, int64_t nowUtc) {
    if (m.running && !stillOnBattery(m, r)) m.running = 0;
    if (m.running) {
        const uint32_t used = r.count - m.lastCount;
        if (m.awake) { // the last wake crashed or browned out before it could sleep
            m.crashes++;
            m.awakeMah += used;
            m.awakeSec += secondsSince(m, nowUtc);
        } else {
            m.sleepMah += used;
            m.sleepSec += secondsSince(m, nowUtc);
        }
        m.lastCount = r.count;
        m.since = nowUtc;
    }
    m.awake = 1;
    seal(m); // now, so that a crash later in this wake is noticed
}

void onSleep(Meter &m, const Reading &r, int64_t nowUtc, bool clockValid, uint32_t awakeMs, bool wifiOk) {
    if (m.running && !stillOnBattery(m, r)) m.running = 0;
    if (m.running) {
        const uint32_t sec = (awakeMs + 500) / 1000;
        m.awakeMah += r.count - m.lastCount;
        m.awakeSec += sec;
        if (sec > m.longestSec) m.longestSec = sec;
        m.wakes++;
        if (!wifiOk) m.wifiFails++;
    } else if (r.ok && !r.usb && clockValid) {
        clear(m);
        m.running = 1;
    }
    m.lastCount = r.count;
    m.since = nowUtc;
    m.awake = 0;
    seal(m);
}

Text describe(const Meter &m) {
    Text t = {};
    constexpr size_t kLen = sizeof t.line[0];
    const uint32_t total = m.sleepSec + m.awakeSec;
    if (total == 0) {
        snprintf(t.line[0], kLen, "%s", m.running ? "Meting: gestart" : "Meting: start zonder");
        if (!m.running) snprintf(t.line[1], kLen, "USB-kabel");
        return t;
    }
    char hours[16], current[16];
    tenths(hours, sizeof hours, (uint32_t)((total + 180ull) / 360));
    const uint32_t s = m.sleepSec;
    tenths(current, sizeof current, s ? (uint32_t)((m.sleepMah * 36000ull + s / 2) / s) : 0);
    const uint32_t passes = m.wakes + m.crashes;
    snprintf(t.line[0], kLen, "Meting%s: %s uur", m.running ? "" : " klaar", hours);
    snprintf(t.line[1], kLen, "slaap %umAh %smA", (unsigned)m.sleepMah, current);
    snprintf(t.line[2], kLen, "%u updates %u mAh", (unsigned)passes, (unsigned)m.awakeMah);
    snprintf(t.line[3], kLen, "gem. %u s, max %u s", (unsigned)(passes ? (m.awakeSec + passes / 2) / passes : 0),
             (unsigned)m.longestSec);
    snprintf(t.line[4], kLen, "wifi weg %u, crash %u", (unsigned)m.wifiFails, (unsigned)m.crashes);
    return t;
}

} // namespace power
