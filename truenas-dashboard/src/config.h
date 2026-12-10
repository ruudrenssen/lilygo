// Settings that are safe to commit. Secrets live in secrets.h (not committed).
#pragma once

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Copy src/secrets.example.h to src/secrets.h and fill in your WiFi and TrueNAS details."
#endif

// WebSocket JSON-RPC endpoint (TrueNAS SCALE 24.10 and later; the only API left in 26).
#ifndef TRUENAS_API_PATH
#define TRUENAS_API_PATH "/api/current"
#endif

// TLS is on by default: TrueNAS revokes an API key that is sent over plain
// HTTP/WS. The certificate is not verified (TrueNAS ships a self-signed one).
#ifndef TRUENAS_USE_TLS
#define TRUENAS_USE_TLS 1
#endif

// How often to refresh the screen, in minutes. Each refresh flashes the panel.
#ifndef REFRESH_MINUTES
#define REFRESH_MINUTES 5
#endif

// POSIX TZ string for the "updated at" clock. Default: Amsterdam.
#ifndef TIMEZONE
#define TIMEZONE "CET-1CEST,M3.5.0,M10.5.0/3"
#endif

#ifndef NTP_SERVER
#define NTP_SERVER "pool.ntp.org"
#endif
