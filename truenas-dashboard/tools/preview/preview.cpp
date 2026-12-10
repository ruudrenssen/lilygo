// Renders the dashboard screens with made-up data to PNG-ready PGM files, so
// layout changes can be checked without flashing the board. See README.md.
#include <stdio.h>
#include <string.h>
#include <vector>

#include "epd_driver.h"
#include "nas_model.h"
#include "ui.h"

static void save(const std::vector<uint8_t> &fb, const char *path) {
    FILE *f = fopen(path, "wb");
    fprintf(f, "P5\n%d %d\n255\n", EPD_WIDTH, EPD_HEIGHT);
    for (int y = 0; y < EPD_HEIGHT; y++)
        for (int x = 0; x < EPD_WIDTH; x++) {
            uint8_t b = fb[y * EPD_WIDTH / 2 + x / 2];
            uint8_t v = (x % 2) ? (b >> 4) : (b & 0x0F);
            fputc(v * 17, f);
        }
    fclose(f);
    printf("wrote %s\n", path);
}

static void pool(nas::Snapshot &s, const char *name, const char *status, bool healthy,
                 double sizeTiB, double usedFrac, const char *scan = "") {
    nas::Pool &p = s.pools[s.poolCount++];
    s.poolTotal++;
    strcpy(p.name, name);
    strcpy(p.status, status);
    p.healthy = healthy;
    p.size = (uint64_t)(sizeTiB * 1099511627776.0);
    p.allocated = (uint64_t)(p.size * usedFrac);
    p.free = p.size - p.allocated;
    strcpy(p.scan, scan);
}

static void alert(nas::Snapshot &s, const char *level, const char *text) {
    nas::Alert &a = s.alerts[s.alertCount++];
    s.alertTotal++;
    strcpy(a.level, level);
    strcpy(a.text, text);
    a.rank = nas::severityRank(level);
    if (a.rank >= 4) s.alertsCritical++;
    else if (a.rank == 3) s.alertsWarning++;
    else s.alertsInfo++;
}

static nas::Snapshot base() {
    nas::Snapshot s;
    strcpy(s.hostname, "nas");
    strcpy(s.version, "25.04.2.4");
    s.uptimeSeconds = 12 * 86400 + 4 * 3600;
    s.cores = 8;
    s.load[0] = 0.42f; s.load[1] = 0.61f; s.load[2] = 0.58f;
    s.physmem = 32ULL << 30;
    s.haveRealtime = true;
    s.cpuPercent = 18;
    s.cpuTemp = 47;
    s.memTotal = 32ULL << 30;
    s.memAvailable = 9ULL << 30;
    s.arcSize = 17ULL << 30;
    strcpy(s.netIf, "enp3s0");
    s.netRx = 1250000;
    s.netTx = 48000;
    return s;
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    char path[512];
    std::vector<uint8_t> fb(EPD_WIDTH * EPD_HEIGHT / 2);
    ui::Status ok;
    ok.haveData = ok.lastFetchOk = true;
    strcpy(ok.dataTime, "14:32");
    strcpy(ok.attemptTime, "14:32");
    ok.rssi = -61;
    ok.batteryVolts = 4.02f;

    // 1. Everything fine
    nas::Snapshot s = base();
    pool(s, "tank", "ONLINE", true, 14.5, 0.62);
    pool(s, "apps", "ONLINE", true, 0.93, 0.21);
    alert(s, "INFO", "An update is available for TrueNAS (25.04.2.5).");
    ui::renderDashboard(fb.data(), s, ok);
    snprintf(path, sizeof path, "%s/dashboard-ok.pgm", dir);
    save(fb, path);

    // 2. Trouble: degraded pool, scrub running, several alerts, 4+ pools
    nas::Snapshot t = base();
    t.cpuPercent = 93;
    pool(t, "tank", "DEGRADED", false, 14.5, 0.91, "RESILVER 37%");
    pool(t, "apps", "ONLINE", true, 0.93, 0.21);
    pool(t, "backup", "ONLINE", true, 7.2, 0.48, "SCRUB 12%");
    pool(t, "scratch", "ONLINE", true, 1.8, 0.05);
    t.poolTotal = 5;
    alert(t, "CRITICAL", "Pool tank state is DEGRADED: One or more devices has been removed by the administrator. Sufficient replicas exist for the pool to continue functioning in a degraded state.");
    alert(t, "ERROR", "Device /dev/sdc is causing slow I/O on pool tank.");
    alert(t, "WARNING", "Space usage for pool \"tank\" is 91%. Optimal pool performance requires used space remain below 80%.");
    alert(t, "WARNING", "SMART test on sdb failed.");
    alert(t, "INFO", "An update is available for TrueNAS (25.04.2.5).");
    ui::renderDashboard(fb.data(), t, ok);
    snprintf(path, sizeof path, "%s/dashboard-trouble.pgm", dir);
    save(fb, path);

    ui::renderAlerts(fb.data(), t, ok);
    snprintf(path, sizeof path, "%s/alerts.pgm", dir);
    save(fb, path);

    // 3. Last fetch failed, stale data without realtime stats
    nas::Snapshot u = base();
    u.haveRealtime = false;
    pool(u, "tank", "ONLINE", true, 14.5, 0.62);
    ui::Status failed = ok;
    failed.lastFetchOk = false;
    strcpy(failed.attemptTime, "14:37");
    strcpy(failed.error, "cannot reach TrueNAS");
    ui::renderDashboard(fb.data(), u, failed);
    snprintf(path, sizeof path, "%s/dashboard-stale.pgm", dir);
    save(fb, path);

    ui::renderMessage(fb.data(), "Connecting to WiFi", "home-network");
    snprintf(path, sizeof path, "%s/message.pgm", dir);
    save(fb, path);
    return 0;
}
