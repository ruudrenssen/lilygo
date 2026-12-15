# Home dashboard

An always-on screen for the house on the LilyGo T5 4.7" e-paper board
(ESP32-S3), in Dutch.

![Dashboard preview](docs/preview-normal.png)

- **Left:** the next days with a waste pickup (RD4), for example "VANDAAG Papier",
  "DONDERDAG Restafval". Today's pickup is in a black box. From 18:00 today's
  pickup drops off and "MORGEN" leads, because that's when the bin goes out.
- **Date**: the day in big digits and the month.
- **Weather** in Kerkrade from Open-Meteo: an icon for the next 4 hours, the current
  temperature, and today's min/max.
- **Electricity price** for the next 12 hours, one bar per quarter, from
  [dynamisch-tarief.nl](https://www.dynamisch-tarief.nl/stroomprijs/api) (all-in
  price incl. taxes). The current quarter is black and marked with a triangle;
  the dashed line marks the highest price. On the right: the lowest and highest
  price ("€0,21 – €0,37") and the current one, big. When dynamisch-tarief.nl doesn't have
  the next 12 hours yet, the rest comes from EnergyZero's hourly prices, made
  all-in with the energy tax and markup learned from dynamisch-tarief.nl; the
  status line then says "prijzen deels EnergyZero". dynamisch-tarief.nl is asked again
  every quarter, so its own prices take over as soon as it has them.
- **Internet badge**, only when something is wrong. It reads the UniFi gateway
  every 2 minutes and redraws right away when a line goes down or comes back:

  | Situation | Badge |
  | --- | --- |
  | KPN (backup, WAN2) down | outlined "KPN offline" |
  | Odido (main, WAN) down | black "Odido offline, via KPN" |
  | both down | black "Geen internet" |
  | gateway doesn't answer twice in a row | black "Router onbereikbaar" |

  ![KPN offline](docs/preview-kpn-offline.png)

- **Under the date:** "bijgewerkt: 01:46", when the screen was drawn, plus any source whose data is old
  ("weer van 14:05") and "Geen WiFi" when the board lost WiFi.

The whole screen redraws every 15 minutes (1 minute past the quarter, with new
prices) and right away when the internet badge changes. Weather is fetched every
hour, the waste calendar at 0:00 (retried every 10 minutes when it fails). Tap
the screen or press the button next to the USB port (IO21) to fetch everything
again. "bijgewerkt: 01:46" under the date (bottom right when there are no prices) says when the screen was
drawn, after any source whose data is old.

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
pio run -e t5-s3 -t upload
pio device monitor                       # optional: watch the log
```

`src/secrets.h` is git-ignored, and the firmware never logs the key or the WiFi
password. If the upload doesn't start, hold BOOT, press RST, release BOOT, and
try again.

Settings in `src/config.h` (or `-D` build flags): the RD4 address
(`RD4_POSTCODE`, `RD4_HOUSE_NUMBER`), `WEATHER_LAT`/`WEATHER_LON`/`WEATHER_PLACE`,
`WAN1_NAME`/`WAN2_NAME`, `REFRESH_MINUTES`, `WAN_POLL_SECONDS`, `TIMEZONE`.

## Tests and preview

```sh
pio test -e native          # parsing and decision logic, on your computer
tools/capture.sh            # save real responses from all four sources as test fixtures
tools/capture.sh outage     # same for the gateway, with KPN unplugged
tools/preview/build.sh      # render the screen in several situations to tools/preview/out/
```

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
