#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "epd_driver.h"
#include "roboto12.h"
#include "roboto18.h"
#include "roboto32.h"

namespace ui {

namespace {

// 4-bit gray levels: 0 = black, 15 = white.
constexpr uint8_t kBlack = 0, kDark = 5, kMid = 9, kLight = 13, kWhite = 15;
inline uint8_t c8(uint8_t level4) { return (uint8_t)(level4 * 17); }

const GFXfont *const kSmall = &Roboto12;
const GFXfont *const kMedium = &Roboto18;
const GFXfont *const kLarge = &Roboto32;

constexpr int kMargin = 24;
constexpr int kRight = EPD_WIDTH - kMargin;

// Dashboard regions
constexpr int kHeaderLine = 84;
constexpr int kColTop = 136;
constexpr int kColHeight = 252;
constexpr int kLeftX = kMargin, kColW = 440;
constexpr int kRightX = EPD_WIDTH - kMargin - kColW;
constexpr int kAlertX = kMargin, kAlertY = 392, kAlertW = EPD_WIDTH - 2 * kMargin, kAlertH = 104;
constexpr int kFooterBaseline = 528;

// Replaces non-ASCII characters (the bundled fonts are ASCII only) but keeps
// spacing as written. Text from TrueNAS is cleaned up earlier by sanitizeText.
void ascii(const char *in, char *out, size_t len) {
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)(in ? in : ""); *p && o + 1 < len; p++) {
        if (*p < 0x80) out[o++] = (char)*p;
        else if ((*p & 0xC0) != 0x80) out[o++] = '?';
    }
    out[o] = '\0';
}

int textWidth(const GFXfont *f, const char *s) {
    if (!s || !*s) return 0;
    int32_t x = 0, y = 100, x1, y1, w, h;
    get_text_bounds(f, s, &x, &y, &x1, &y1, &w, &h, nullptr);
    return w;
}

// Draws ASCII text with its baseline at y. Returns the x after the text.
int text(uint8_t *fb, const GFXfont *f, int x, int y, const char *s,
         uint8_t fg = kBlack, uint8_t bg = kWhite) {
    if (!s || !*s) return x;
    char clean[256];
    ascii(s, clean, sizeof clean);
    FontProperties p = {};
    p.fg_color = fg;
    p.bg_color = bg;
    p.fallback_glyph = '?';
    p.flags = 0;
    int32_t cx = x, cy = y;
    write_mode(f, clean, &cx, &cy, fb, BLACK_ON_WHITE, &p);
    return cx;
}

void textRight(uint8_t *fb, const GFXfont *f, int right, int y, const char *s,
               uint8_t fg = kBlack, uint8_t bg = kWhite) {
    char clean[256];
    ascii(s, clean, sizeof clean);
    text(fb, f, right - textWidth(f, clean), y, clean, fg, bg);
}

void textCenter(uint8_t *fb, const GFXfont *f, int y, const char *s, uint8_t fg = kBlack) {
    char clean[256];
    ascii(s, clean, sizeof clean);
    text(fb, f, (EPD_WIDTH - textWidth(f, clean)) / 2, y, clean, fg);
}

// Copies `s` into out, cut with "..." so that it fits in maxW pixels.
void fit(const GFXfont *f, const char *s, int maxW, char *out, size_t len) {
    ascii(s, out, len);
    if (textWidth(f, out) <= maxW) return;
    size_t n = strlen(out);
    while (n > 0) {
        n--;
        while (n > 0 && out[n - 1] == ' ') n--;
        if (n + 4 > len) continue;
        memcpy(out + n, "...", 4);
        if (textWidth(f, out) <= maxW) return;
    }
}

// Word-wraps `s` to at most maxLines lines of maxW pixels; the last line is
// cut with "...". Returns the number of lines written.
int wrap(const GFXfont *f, const char *s, int maxW, char lines[][160], int maxLines) {
    char clean[256];
    nas::sanitizeText(s, clean, sizeof clean);
    const char *p = clean;
    int n = 0;
    while (*p && n < maxLines) {
        if (n == maxLines - 1) {
            fit(f, p, maxW, lines[n], 160);
            return n + 1;
        }
        // Grow the line word by word.
        size_t best = 0, i = 0, len = strlen(p);
        char buf[160];
        while (i <= len && i < sizeof buf) {
            if (p[i] == ' ' || p[i] == '\0') {
                memcpy(buf, p, i);
                buf[i] = '\0';
                if (textWidth(f, buf) > maxW) break;
                best = i;
                if (p[i] == '\0') break;
            }
            i++;
        }
        if (best == 0) { // one very long word
            fit(f, p, maxW, lines[n], 160);
            return n + 1;
        }
        memcpy(lines[n], p, best);
        lines[n][best] = '\0';
        n++;
        p += best;
        while (*p == ' ') p++;
    }
    return n;
}

void rect(uint8_t *fb, int x, int y, int w, int h, int thickness, uint8_t level) {
    for (int i = 0; i < thickness; i++)
        epd_draw_rect(x + i, y + i, w - 2 * i, h - 2 * i, c8(level), fb);
}

void bar(uint8_t *fb, int x, int y, int w, int h, float pct, bool alarm) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    epd_fill_rect(x, y, w, h, c8(kLight + 1), fb);
    int fill = (int)(w * pct / 100.0f + 0.5f);
    if (fill > 0) epd_fill_rect(x, y, fill, h, c8(alarm ? kBlack : kMid), fb);
    epd_draw_rect(x, y, w, h, c8(kDark), fb);
}

// A pill with text: outlined when ok, solid black when not.
void badge(uint8_t *fb, int right, int baseline, const char *label, bool ok) {
    int w = textWidth(kSmall, label) + 20;
    int h = 30, y = baseline - 23;
    int x = right - w;
    if (ok) {
        rect(fb, x, y, w, h, 2, kDark);
        text(fb, kSmall, x + 10, baseline, label, kDark);
    } else {
        epd_fill_rect(x, y, w, h, c8(kBlack), fb);
        text(fb, kSmall, x + 10, baseline, label, kWhite, kBlack);
    }
}

void sectionLabel(uint8_t *fb, int x, const char *label) {
    text(fb, kSmall, x, 122, label, kMid);
}

void drawHeader(uint8_t *fb, const char *title, const char *line1, const char *line2) {
    char buf[64];
    fit(kLarge, title, 520, buf, sizeof buf);
    text(fb, kLarge, kMargin, 66, buf);
    if (line1) textRight(fb, kSmall, kRight, 36, line1, kDark);
    if (line2) textRight(fb, kSmall, kRight, 68, line2, kDark);
    epd_fill_rect(kMargin, kHeaderLine, EPD_WIDTH - 2 * kMargin, 2, c8(kBlack), fb);
}

void drawFooter(uint8_t *fb, const Status &st, const char *hint) {
    char left[160];
    if (st.lastFetchOk || !st.attemptTime[0]) {
        snprintf(left, sizeof left, "Updated %s   %s", st.dataTime, hint);
    } else if (st.haveData) {
        snprintf(left, sizeof left, "Data from %s. Update failed %s: %s", st.dataTime, st.attemptTime,
                 st.error);
    } else {
        snprintf(left, sizeof left, "Update failed %s: %s", st.attemptTime, st.error);
    }
    char right[48] = "";
    size_t o = 0;
    if (st.rssi != 0) o += snprintf(right + o, sizeof right - o, "WiFi %d dBm", st.rssi);
    if (st.batteryVolts > 0.5f)
        snprintf(right + o, sizeof right - o, "%s%.2f V", o ? "   " : "", st.batteryVolts);
    int rw = textWidth(kSmall, right);
    char fitted[160];
    fit(kSmall, left, kRight - kMargin - rw - 24, fitted, sizeof fitted);
    text(fb, kSmall, kMargin, kFooterBaseline, fitted, st.lastFetchOk ? kMid : kBlack);
    textRight(fb, kSmall, kRight, kFooterBaseline, right, kMid);
}

// --- dashboard pieces ---

void drawPools(uint8_t *fb, const nas::Snapshot &s) {
    sectionLabel(fb, kLeftX, "STORAGE");
    if (s.poolTotal > s.poolCount) {
        char more[32];
        snprintf(more, sizeof more, "+%u more", (unsigned)(s.poolTotal - s.poolCount));
        textRight(fb, kSmall, kLeftX + kColW, 122, more, kMid);
    }
    if (s.poolCount == 0) {
        text(fb, kMedium, kLeftX, kColTop + 40, "No pools", kDark);
        return;
    }
    bool compact = s.poolCount > 3;
    int blockH = compact ? kColHeight / (int)s.poolCount : 84;
    char a[24], b[24], line[96];
    for (size_t i = 0; i < s.poolCount; i++) {
        const nas::Pool &p = s.pools[i];
        int y = kColTop + (int)i * blockH;
        float pct = nas::percent(p.allocated, p.size);
        bool ok = p.healthy && strcmp(p.status, "ONLINE") == 0;
        nas::formatBytes(p.allocated, a, sizeof a);
        nas::formatBytes(p.size, b, sizeof b);
        if (compact) {
            text(fb, kSmall, kLeftX, y + 22, p.name);
            snprintf(line, sizeof line, "%.0f%% of %s%s%s", pct, b, ok ? "" : "  ", ok ? "" : p.status);
            textRight(fb, kSmall, kLeftX + kColW, y + 22, line, ok ? kDark : kBlack);
            bar(fb, kLeftX, y + 30, kColW, 14, pct, pct >= 85 || !ok);
            continue;
        }
        char name[40];
        fit(kMedium, p.name, kColW - 150, name, sizeof name);
        text(fb, kMedium, kLeftX, y + 30, name);
        badge(fb, kLeftX + kColW, y + 28, p.status, ok);
        bar(fb, kLeftX, y + 40, kColW, 16, pct, pct >= 85 || !ok);
        snprintf(line, sizeof line, "%s of %s used (%.0f%%)", a, b, pct);
        text(fb, kSmall, kLeftX, y + 80, line, kDark);
        if (p.scan[0]) textRight(fb, kSmall, kLeftX + kColW, y + 80, p.scan, kBlack);
    }
}

void drawSystem(uint8_t *fb, const nas::Snapshot &s) {
    sectionLabel(fb, kRightX, "SYSTEM");
    const int x = kRightX, w = kColW;
    char v[96], a[24], b[24];

    // CPU
    int y = kColTop;
    text(fb, kMedium, x, y + 30, "CPU");
    if (!s.haveRealtime) {
        textRight(fb, kMedium, x + w, y + 30, "n/a");
    } else if (s.cpuTemp >= 0) {
        // "18%   47°C", with the degree sign drawn as a small circle.
        char pct[16], temp[16];
        snprintf(pct, sizeof pct, "%.0f%%", s.cpuPercent);
        snprintf(temp, sizeof temp, "%.0f", s.cpuTemp);
        int cW = textWidth(kMedium, "C"), tW = textWidth(kMedium, temp);
        int cX = x + w - cW, degX = cX - 9, tX = degX - 7 - tW;
        text(fb, kMedium, cX, y + 30, "C");
        epd_draw_circle(degX, y + 8, 4, c8(kBlack), fb);
        epd_draw_circle(degX, y + 8, 3, c8(kBlack), fb);
        text(fb, kMedium, tX, y + 30, temp);
        textRight(fb, kMedium, tX - 36, y + 30, pct);
    } else {
        snprintf(v, sizeof v, "%.0f%%", s.cpuPercent);
        textRight(fb, kMedium, x + w, y + 30, v);
    }
    bar(fb, x, y + 40, w, 16, s.haveRealtime ? s.cpuPercent : 0, s.cpuPercent >= 90);
    snprintf(v, sizeof v, "%d cores   load %.2f / %.2f / %.2f", s.cores, s.load[0], s.load[1], s.load[2]);
    text(fb, kSmall, x, y + 80, v, kDark);

    // Memory
    y += 84;
    text(fb, kMedium, x, y + 30, "Memory");
    uint64_t total = s.memTotal ? s.memTotal : s.physmem;
    uint64_t used = (s.haveRealtime && s.memTotal > s.memAvailable) ? s.memTotal - s.memAvailable : 0;
    float pct = nas::percent(used, total);
    nas::formatBytes(used, a, sizeof a);
    nas::formatBytes(total, b, sizeof b);
    if (s.haveRealtime) {
        // "23.0 / 32.0 GiB": drop the unit from the first number when both match.
        const char *ua = strchr(a, ' '), *ub = strchr(b, ' ');
        if (ua && ub && strcmp(ua, ub) == 0) snprintf(v, sizeof v, "%.*s / %s", (int)(ua - a), a, b);
        else snprintf(v, sizeof v, "%s / %s", a, b);
    }
    else snprintf(v, sizeof v, "%s", b);
    textRight(fb, kMedium, x + w, y + 30, v);
    bar(fb, x, y + 40, w, 16, pct, pct >= 95);
    if (s.haveRealtime) {
        nas::formatBytes(s.arcSize, a, sizeof a);
        nas::formatBytes(s.memAvailable, b, sizeof b);
        snprintf(v, sizeof v, "ZFS cache %s   available %s", a, b);
    } else {
        snprintf(v, sizeof v, "live stats unavailable");
    }
    text(fb, kSmall, x, y + 80, v, kDark);

    // Network
    y += 84;
    text(fb, kMedium, x, y + 30, "Network");
    if (s.haveRealtime && s.netIf[0]) {
        textRight(fb, kSmall, x + w, y + 28, s.netIf, kDark);
        nas::formatRate(s.netRx, a, sizeof a);
        nas::formatRate(s.netTx, b, sizeof b);
        int nx = text(fb, kSmall, x, y + 68, "in ", kDark);
        nx = text(fb, kMedium, nx, y + 68, a);
        nx = text(fb, kSmall, nx + 28, y + 68, "out ", kDark);
        text(fb, kMedium, nx, y + 68, b);
    } else {
        textRight(fb, kMedium, x + w, y + 30, "n/a");
    }
}

const char *shortLevel(const char *level) {
    if (strcmp(level, "WARNING") == 0) return "WARN";
    if (strcmp(level, "CRITICAL") == 0) return "CRIT";
    if (strcmp(level, "EMERGENCY") == 0) return "EMERG";
    return level;
}

void alertCounts(const nas::Snapshot &s, char *buf, size_t len) {
    if (s.alertTotal == 0) {
        snprintf(buf, len, "No active alerts");
        return;
    }
    size_t o = 0;
    auto add = [&](size_t n, const char *what) {
        if (!n || o >= len) return;
        o += snprintf(buf + o, len - o, "%s%u %s", o ? "   " : "", (unsigned)n, what);
    };
    add(s.alertsCritical, "critical");
    add(s.alertsWarning, s.alertsWarning == 1 ? "warning" : "warnings");
    add(s.alertsInfo, "info");
}

void drawAlertBox(uint8_t *fb, const nas::Snapshot &s) {
    bool bad = s.alertsCritical > 0;
    rect(fb, kAlertX, kAlertY, kAlertW, kAlertH, bad ? 4 : 2, bad ? kBlack : kMid);
    text(fb, kMedium, kAlertX + 16, kAlertY + 36, "Alerts");
    char counts[96];
    alertCounts(s, counts, sizeof counts);
    textRight(fb, kSmall, kAlertX + kAlertW - 16, kAlertY + 34, counts, bad ? kBlack : kDark);

    const int levelX = kAlertX + 16, textX = kAlertX + 100, textW = kAlertW - 116;
    for (size_t i = 0; i < s.alertCount && i < 2; i++) {
        int y = kAlertY + 66 + (int)i * 28;
        const nas::Alert &al = s.alerts[i];
        text(fb, kSmall, levelX, y, shortLevel(al.level), al.rank >= 4 ? kBlack : kDark);
        char line[200];
        bool more = (i == 1 && s.alertTotal > 2);
        int w = textW;
        if (more) {
            char m[24];
            snprintf(m, sizeof m, "+%u more", (unsigned)(s.alertTotal - 2));
            textRight(fb, kSmall, kAlertX + kAlertW - 16, y, m, kMid);
            w -= textWidth(kSmall, m) + 20;
        }
        fit(kSmall, al.text, w, line, sizeof line);
        text(fb, kSmall, textX, y, line);
    }
}

} // namespace

bool hitAlertsBox(int x, int y) {
    return x >= kAlertX && x < kAlertX + kAlertW && y >= kAlertY && y < kAlertY + kAlertH;
}

void renderDashboard(uint8_t *fb, const nas::Snapshot &s, const Status &st) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    char l1[64], l2[64], up[24];
    snprintf(l1, sizeof l1, "TrueNAS %s", s.version);
    nas::formatUptime(s.uptimeSeconds, up, sizeof up);
    snprintf(l2, sizeof l2, "up %s", up);
    drawHeader(fb, s.hostname[0] ? s.hostname : "TrueNAS", l1, l2);
    drawPools(fb, s);
    drawSystem(fb, s);
    drawAlertBox(fb, s);
    drawFooter(fb, st, "Tap alerts for details, elsewhere to refresh");
}

void renderAlerts(uint8_t *fb, const nas::Snapshot &s, const Status &st) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    char counts[96];
    alertCounts(s, counts, sizeof counts);
    drawHeader(fb, "Alerts", counts, s.hostname);

    const int levelX = kMargin, textX = kMargin + 110, textW = kRight - textX;
    int y = kHeaderLine + 44;
    size_t shown = 0;
    for (size_t i = 0; i < s.alertCount; i++) {
        const nas::Alert &al = s.alerts[i];
        char lines[2][160];
        int n = wrap(kSmall, al.text, textW, lines, 2);
        int needed = n * 29;
        if (y + needed - 29 > 488) break;
        text(fb, kSmall, levelX, y, shortLevel(al.level), al.rank >= 4 ? kBlack : kDark);
        for (int l = 0; l < n; l++) text(fb, kSmall, textX, y + l * 29, lines[l]);
        y += needed + 14;
        shown++;
    }
    if (s.alertTotal == 0) {
        text(fb, kMedium, kMargin, y + 10, "Nothing to report.", kDark);
    } else if (shown < s.alertTotal) {
        char more[48];
        snprintf(more, sizeof more, "+%u more in the TrueNAS web UI", (unsigned)(s.alertTotal - shown));
        text(fb, kSmall, textX, y, more, kMid);
    }
    drawFooter(fb, st, "Tap anywhere to go back");
}

void renderMessage(uint8_t *fb, const char *title, const char *detail) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    textCenter(fb, kLarge, 250, title);
    if (detail && *detail) {
        char lines[3][160];
        int n = wrap(kMedium, detail, EPD_WIDTH - 160, lines, 3);
        for (int i = 0; i < n; i++) textCenter(fb, kMedium, 320 + i * 44, lines[i], kDark);
    }
}

} // namespace ui
