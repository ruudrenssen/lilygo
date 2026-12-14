// Settings that are safe to commit. Secrets live in secrets.h (not committed).
#pragma once

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Copy src/secrets.example.h to src/secrets.h and fill in your WiFi and UniFi details."
#endif

// Address for the RD4 waste calendar.
#ifndef RD4_POSTCODE
#define RD4_POSTCODE "6466 GW"
#endif
#ifndef RD4_HOUSE_NUMBER
#define RD4_HOUSE_NUMBER "36"
#endif
#ifndef RD4_HOUSE_EXT
#define RD4_HOUSE_EXT ""
#endif

// Weather location (Open-Meteo).
#ifndef WEATHER_LAT
#define WEATHER_LAT 50.8579
#endif
#ifndef WEATHER_LON
#define WEATHER_LON 6.0092
#endif
#ifndef WEATHER_PLACE
#define WEATHER_PLACE "Kerkrade"
#endif
// The weather icon shows the most severe forecast of this many hours, from now.
#ifndef WEATHER_ICON_HOURS
#define WEATHER_ICON_HOURS 4
#endif

// Names for the UniFi WAN ports: WAN = main line, WAN2 = backup.
#ifndef WAN1_NAME
#define WAN1_NAME "Odido"
#endif
#ifndef WAN2_NAME
#define WAN2_NAME "KPN"
#endif

// Full screen refresh (and price fetch) interval, in minutes.
#ifndef REFRESH_MINUTES
#define REFRESH_MINUTES 15
#endif

// How often to ask the gateway whether both lines are up, in seconds.
// Checking costs no screen refresh; the screen only redraws on a change.
#ifndef WAN_POLL_SECONDS
#define WAN_POLL_SECONDS 120
#endif

// POSIX TZ string. Default: Amsterdam.
#ifndef TIMEZONE
#define TIMEZONE "CET-1CEST,M3.5.0,M10.5.0/3"
#endif

#ifndef NTP_SERVER
#define NTP_SERVER "pool.ntp.org"
#endif
