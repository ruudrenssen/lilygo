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

// The board wakes, fetches and redraws every this many minutes, in deep sleep in between.
#ifndef REFRESH_MINUTES
#define REFRESH_MINUTES 15
#endif

// How long a wake may wait for WiFi and the clock before it gives up and
// sleeps again (showing the saved data), in milliseconds.
#ifndef WIFI_TIMEOUT_MS
#define WIFI_TIMEOUT_MS 20000
#endif

// POSIX TZ string. Default: Amsterdam.
#ifndef TIMEZONE
#define TIMEZONE "CET-1CEST,M3.5.0,M10.5.0/3"
#endif

#ifndef NTP_SERVER
#define NTP_SERVER "pool.ntp.org"
#endif

// T5 E-Paper S3 Pro only: 1 measures the battery use and shows it at the bottom left
// (the t5-pro-meter env sets this).
#ifndef POWER_METER
#define POWER_METER 0
#endif

// T5 E-Paper S3 Pro only: 1 turns the picture 180 degrees.
#ifndef SCREEN_UPSIDE_DOWN
#define SCREEN_UPSIDE_DOWN 0
#endif

// T5 E-Paper S3 Pro only: the panel's VCOM voltage in millivolts.
#ifndef PANEL_VCOM_MV
#define PANEL_VCOM_MV -1600
#endif
