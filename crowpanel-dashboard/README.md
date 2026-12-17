# Home dashboard on the CrowPanel 5.79"

The [home dashboard](../home-dashboard/) on an Elecrow CrowPanel ESP32 5.79"
e-paper display (792×272, black and white), in Dutch. Same information, laid
out in three columns:

![Dashboard preview](docs/preview-normal.png)

- **Left:** the next three days with a waste pickup (RD4). The coming pickup is
  in a black box from 18:00 the evening before ("MORGEN") until 13:00 on the day.
- **Middle:** the date on top, a big weather icon (most severe of the next 4
  hours) and the current temperature, then "Kerkrade · 3° tot 9°" and
  "bijgewerkt: 14:02". The internet badge covers the date when a line is down
  (same texts as the LilyGo).
- **Right:** the current electricity price, the day's range, and the next 16
  hours by quarter. The current quarter is black, the others a fine checkered
  pattern (the panel has no gray).

![Evening before a pickup](docs/preview-evening-before-pickup.png)
![Odido offline](docs/preview-odido-offline.png)

All text uses hand-drawn bitmap fonts (X11 Adobe Helvetica, 14 to 34 px), each
made for exactly the pixel size it is shown at, so even small letters are sharp
on a panel without gray. Only the big temperature digits are Roboto Condensed.
The screen is drawn upside down (rotation 180°), as the board hangs.

## How it runs

On USB, always on. Every minute on the minute it checks the internet lines on the
UniFi gateway and redraws the screen without the black flash (partial
refresh). Once an hour, on the hour, it does a full refresh with a short flash
to clear ghosting. Prices are fetched every quarter, the weather every hour,
the waste calendar once a day; when a source fails the last good data stays.

Press **MENU** to fetch everything again and do a full refresh. The other
buttons and the rotary switch do nothing.

A battery isn't supported: the board can't measure its battery, and staying
awake with WiFi would empty it within days.

## Build and flash

```sh
cd crowpanel-dashboard
cp src/secrets.example.h src/secrets.h   # then fill in WiFi + UniFi details
pio run -e crowpanel -t upload
pio device monitor                       # optional: one [tick] line per minute
```

`src/secrets.h` is git-ignored, and the firmware never logs the key or the WiFi
password. For the UniFi API key, see the [LilyGo README](../home-dashboard/README.md#unifi-api-key).
Settings in `src/config.h`: RD4 address, weather location, WAN names, `MENU_BUTTON`,
`WIFI_TIMEOUT_MS`, `TIMEZONE`.

`tools/panel-test/` is a small sketch that checks the panel driver: a frame, the
line where the panel's two controllers meet (x = 396), and ten flash-free updates.

## Code

- `src/ui.cpp`: the layout, drawn on any Adafruit GFX target (GxEPD2 on the board).
- `src/main.cpp`: WiFi, the minute loop, the panel (GxEPD2 `GxEPD2_579_GDEY0579T93`).
- `lib/crowtick`: when to redraw and how (partial or full).
- `../shared/homemodel`, `../shared/homefetch`: data sources, parsing and when each
  is due, shared with the LilyGo dashboard.

## Tests and preview

```sh
pio test -e native                         # tick logic
tools/preview/build.sh                     # screen in several situations to tools/preview/out/
tools/fonts/make-fonts.sh <roboto-ttf-dir> <helv-bdf-dir>  # regenerate src/fonts/
tools/icons/make-icons.sh [size] [line-px] # regenerate src/weather_icons.h (Playwright, Pillow)
```

The preview needs a C++ compiler and takes Adafruit GFX and ArduinoJson from
`.pio/libdeps` after one `pio run`. It also checks that no column draws outside
its edges and fails if one does. The data model's tests are in `../home-dashboard`
(`pio test -e native` there).

## Board

ESP32-S3-WROOM-1-N8R8 (8 MB flash, 8 MB PSRAM). Panel pins: SCK 12, MOSI 11,
CS 45, DC 46, RST 47, BUSY 48; IO7 switches the panel's power and must be high.
Buttons: MENU IO2, EXIT IO1, rotary IO4/IO5/IO6.
