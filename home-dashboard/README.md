# Home dashboard

A screen for the house on a LilyGo 4.7" e-paper board (ESP32-S3), in Dutch.
It runs on a LiPo battery and sleeps between updates. Two boards are supported,
each with its own build, because their pins differ:

| Board | Build | Refresh button |
| --- | --- | --- |
| T5 4.7" V2.3, without a case | `t5-s3` | SENSOP_VN |
| T5 E-Paper S3 Pro (H752-01), with a case, LoRa and GPS | `t5-pro` | BOOT |

The text below is about the V2.3; [the Pro](#t5-e-paper-s3-pro) lists what differs.

![Dashboard preview](docs/preview-normal.png)

- **Left:** the next days with a waste pickup (RD4), for example "VANDAAG Papier",
  "DONDERDAG Restafval". The coming pickup is in a black box from 18:00 the
  evening before (as "MORGEN", when the bin goes out) until 13:00 on the day
  itself. At 18:00 on the day the pickup drops off the list.

  ![Evening before a pickup](docs/preview-evening-before-pickup.png)
- **Date**: the day in big digits and the month.
- **Weather** in Kerkrade from Open-Meteo: an icon for the next 4 hours, the current
  temperature, and today's min/max.
- **Electricity price** for the next 16 hours, one bar per quarter, from
  [dynamisch-tarief.nl](https://www.dynamisch-tarief.nl/stroomprijs/api) (all-in
  price incl. taxes). The current quarter is black;
  the dashed line marks the highest price. On the left: the lowest and highest
  price ("€0,21 – €0,37") and the current one, big. When dynamisch-tarief.nl doesn't have
  the next 16 hours yet, the rest comes from EnergyZero's hourly prices, made
  all-in with the energy tax and markup learned from dynamisch-tarief.nl.
  dynamisch-tarief.nl is asked again
  every quarter, so its own prices take over as soon as it has them.
- **Internet badge**, only when something is wrong. It reads the UniFi gateway
  at every wake, so a line going down shows within 15 minutes:

  | Situation | Badge |
  | --- | --- |
  | KPN (backup, WAN2) down | outlined "KPN offline" |
  | Odido (main, WAN) down | black "Odido offline, via KPN" |
  | both down | black "Geen internet" |
  | gateway doesn't answer twice in a row | black "Router onbereikbaar" |

  ![KPN offline](docs/preview-kpn-offline.png)

- **Under the date:** only "bijgewerkt: 01:46", when the screen was drawn. Old data
  or a lost WiFi connection show up in the serial log, not on the screen.

- **Battery icon**, top right: filled to the charge level, a lightning bolt
  while charging, full when charged, and an exclamation mark in the last 3%.

  ![Battery icons](docs/preview-battery-icons.png)

## Battery and sleep

The board wakes every 15 minutes (1 minute past the quarter), connects, fetches
what's due, redraws the whole screen and goes back to deep sleep. Prices and the
internet lines are fetched every wake, the weather every hour, the waste
calendar once a day (retried at later wakes when it fails). The last good data
is kept in the board's RTC memory, so a failed fetch or a wake without WiFi
still shows it. "bijgewerkt: 01:46" under the date says when the screen was drawn.

Press the button labelled **SENSOP_VN** (IO21) to wake the board and fetch
everything. Tapping the screen does nothing: the touch chip can't wake the board.
The other two buttons are REST (restart) and STR_100 (hold while flashing).

- **Charging:** plug in USB; the board's charger chip does the rest and always
  charges to full. The board can't see the charger's own status (that only goes
  to the two LEDs), so "charging" and "full" are worked out from how the battery
  voltage moves between wakes: "charging" shows after it rose at two wakes in a
  row (up to half an hour after plugging in). The level is accurate to about ±5%.
- **Empty** (below about 3.3 V at two wakes in a row): the screen says "Batterij leeg" and the board
  stops waking, so the battery isn't drained further. Charge it and press
  SENSOP_VN; plugging in USB alone doesn't wake it.
- **Runtime:** estimated at 3 to 4 weeks on 2000 mAh; not measured yet.

## T5 E-Paper S3 Pro

Same picture and same schedule. What differs (`src/board_t5_pro.cpp`):

- **Refresh button:** BOOT. The front light, touch, LoRa and GPS stay off.
- **Battery icon:** the charger chip can be asked, so charging and full are known
  at the next update instead of guessed. The "Batterij leeg" screen never shows
  while USB is plugged in.
- **Charging** is set to 1 A, like LilyGo's own firmware does for its 1500 mAh battery.
- **Runtime:** not measured.
- **What drains the battery?** Flash the `t5-pro-meter` version, see below.
- **Picture upside down?** Set `SCREEN_UPSIDE_DOWN` to 1 in `src/config.h`.
- **Back to the factory firmware:** it's in LilyGo's
  [firmware folder](https://github.com/Xinyuan-LilyGO/T5S3-4.7-e-paper-PRO/tree/H752-01/firmware).

### Measuring the battery use

`pio run -e t5-pro-meter -t upload` flashes the same dashboard with a measurement
in place of the last agenda row:

![Measurement at the bottom left](docs/preview-meter.png)

| Line | Meaning |
|---|---|
| `Meting: 27,5 uur` | how long it has been measuring |
| `slaap 24mAh 0,9mA` | used while asleep, in total and on average; LilyGo measured 0.87 mA |
| `108 updates 65 mAh` | how often it woke, and what those updates used together |
| `gem. 18 s, max 41 s` | the average and the longest update |
| `wifi weg 0, crash 0` | updates without WiFi, and updates that never finished |

(The numbers in the picture are made up.) It starts when the board first goes to
sleep without a USB cable, and stops when you plug one in ("Meting klaar"); the
totals stay until the next measurement. Give it a few hours: every step is rounded
to whole mAh, and the battery chip may miss part of a very small sleep current. A
large leak shows clearly. Flash `t5-pro` to go back.

Layout and fonts (Roboto, Roboto Condensed) follow Rudy's design of Dec 2026.

## UniFi API key

The board asks the gateway for its health report
(`/proxy/network/api/s/default/stat/health`) with an API key:

1. In UniFi Network, open **Settings → Control Plane → Integrations**.
2. **Create API Key**, give it a name such as `dashboard`, copy the key.

The key is sent only to the gateway, over HTTPS. The gateway's certificate is
self-signed, so it is not verified.

## Build and flash

```sh
cd home-dashboard
cp src/secrets.example.h src/secrets.h   # then fill in WiFi + UniFi details
pio run -e t5-s3 -t upload               # T5 V2.3, without a case
pio run -e t5-pro -t upload              # T5 E-Paper S3 Pro, with a case
pio device monitor                       # optional: watch the log
```

Plug in only the board you're flashing.

`src/secrets.h` is git-ignored, and the firmware never logs the key or the WiFi
password. The board is asleep most of the time, so it may not show up as a USB
port: press SENSOP_VN just before uploading, or hold STR_100, press REST,
release STR_100, and try again. On the Pro, hold BOOT, press RST, release BOOT.
The serial log only shows while it is awake.

Settings in `src/config.h` (or `-D` build flags): the RD4 address
(`RD4_POSTCODE`, `RD4_HOUSE_NUMBER`), `WEATHER_LAT`/`WEATHER_LON`/`WEATHER_PLACE`,
`WAN1_NAME`/`WAN2_NAME`, `REFRESH_MINUTES`, `WIFI_TIMEOUT_MS`, `TIMEZONE`.

## Tests and preview

```sh
pio test -e native          # parsing and decision logic, on your computer
tools/capture.sh            # save real responses from all four sources as test fixtures
tools/capture.sh outage     # same for the gateway, with KPN unplugged
tools/preview/build.sh      # render the screen in several situations to tools/preview/out/
```

The parsing and decision logic lives in `../shared/homemodel`, shared with the
CrowPanel dashboard (`../crowpanel-dashboard`); the tests here cover it.

The preview needs a C/C++ compiler and zlib, and takes LilyGo-EPD47 and
ArduinoJson from `.pio/libdeps` after one `pio run`. `tools/fonts/make-fonts.sh`
regenerates the fonts in `src/fonts/` (Roboto, Apache 2.0) if you want other sizes.
The weather icons are [Lucide](https://lucide.dev) line icons (ISC license),
pre-rendered into `src/weather_icons.h` by `node tools/icons/render.js out` and
`python3 tools/icons/to_header.py out src/weather_icons.h` (needs Playwright and Pillow).
The icon follows the next 4 hours (`WEATHER_ICON_HOURS`): the most severe of Open-Meteo's
hourly weather codes, refreshed every hour. Min/max are for the whole day.

## Data sources

- RD4 waste calendar: `data.rd4.nl/api/v1/waste-calendar` (the JSON behind
  mijn.rd4.nl; not an official public API, so it may change).
- Weather: [Open-Meteo](https://open-meteo.com/) (no key).
- Electricity prices: [dynamisch-tarief.nl](https://www.dynamisch-tarief.nl/stroomprijs/api)
  (no key, hobby project without guarantees), with
  [EnergyZero](https://api.energyzero.nl/v1/energyprices) as fallback (no key, unofficial).
- UniFi Network legacy API on the gateway, with an API key.
