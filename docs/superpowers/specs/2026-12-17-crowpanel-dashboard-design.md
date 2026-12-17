# Home dashboard on the CrowPanel 5.79": design

Date: 2026-12-17 · Board: Elecrow CrowPanel ESP32 E-Paper HMI 5.79" (DIS08792E),
792×272, black and white only · New folder `crowpanel-dashboard/`

## Intent

Rudy has a second e-paper board, a long and low CrowPanel 5.79". It gets the same
home dashboard as the LilyGo T5 (`home-dashboard/`): the RD4 waste calendar, the
weather in Kerkrade, the electricity price, and the internet badge. Presumably a
second view of the same information somewhere else in the house (Claude's reading,
not confirmed). The layout is redone for 792×272 to Rudy's direction, and the text
must be sharp on a panel that has no grays.

## Goals

- Same data, same rules, same Dutch labels as the LilyGo dashboard (see
  `home-dashboard/README.md`): agenda with the black box from 18:00 the evening
  before until 13:00 (`home::highlightDay`), weather icon = most severe of the next
  4 hours, 16 h of quarter prices with the EnergyZero fallback, the internet badge
  only when something is wrong, "bijgewerkt: HH:MM".
- Layout in three columns (Rudy, 17 Dec; he first asked for four, then merged the
  middle two), see Layout below.
- Crisp text: every font is a 1-bit bitmap font generated at exactly the pixel size
  it is drawn at. Never scaled, never anti-aliased.
- Screen refreshes every minute (Rudy, 17 Dec). Runs on USB first (Rudy), so the
  board stays awake with WiFi on; no deep sleep for now.
- The fetch-and-decide code is shared with `home-dashboard/`, so a fix to a data
  source lands on both boards (Rudy picked this approach).

## Non-goals

- Battery icon or "battery empty" screen. Elecrow says the board can't read its
  battery voltage (forum, Jan 2025). Not without a hardware mod.
- Battery operation. A minute cycle needs WiFi and the board awake, which a battery
  can't carry for long. Going on a battery later means a deep-sleep mode with a
  longer interval (the LilyGo cycle, behind a setting); not built now.
- Touch, the rotary switch or menus. One button wakes and refreshes, nothing else.
- Changing what the LilyGo screen shows or how it behaves.

## Anti-goals

- Gray or dithered text edges: they turn into ragged pixels on this panel.
- Fonts or icons drawn with a scale factor (`setTextSize(2)` and the like).
- A LilyGo regression from the code move: its host tests must pass and its preview
  PNGs must come out byte-for-byte the same as before the move, and the serial log
  keeps its messages. The firmware binary itself may differ (code moved between
  files). Claude's call: Rudy flashes the LilyGo once after the move and checks one
  wake cycle.
- Committing secrets. Same `src/secrets.h` rule as `home-dashboard/`; firmware never
  logs keys or passwords. Rudy fills in secrets and flashes; Claude never reads them.

## Constraints

- **Board:** ESP32-S3-WROOM-1-N8R8 (8 MB flash, 8 MB OPI PSRAM: `qio_opi`). Panel is
  two SSD1683 controllers side by side (396 px each, an 8 px gap in RAM addressing).
- **Pins:** e-paper SCK 12, MOSI 11, CS 45, DC 46, RST 47, BUSY 48. **IO7 powers the
  panel and must be HIGH before any SPI** (blank panel with working serial = IO7).
  Buttons: MENU IO2, EXIT IO1, rotary up IO6 / down IO4 / press IO5. All RTC GPIOs.
- **Driver:** GxEPD2 has `GxEPD2_579_GDEY0579T93` (792×272 b/w, SSD1683, handles the
  two controllers). It is assumed to match the CrowPanel's panel; unverified on
  hardware. Fallback: Elecrow's own demo driver (`EPD_Init.c`, 800×272 buffer).
- **Pixels** are 0.1755 mm (~145 ppi), about 1.6× the LilyGo's. Text is sized in
  pixels for this panel, not copied from the LilyGo.
- **Cloud container** can't reach the PlatformIO registry or the data hosts. Host
  tests and previews run here; the board build and flashing go through Rudy's Mac
  (Remote Control, as for earlier PRs).
- `GFXfont` (Adafruit GFX) is the font format GxEPD2 draws: 1 bit per pixel,
  `uint8_t` advance and offsets, so the big digits must stay under 256 px advance.

## Approaches

1. **Separate CrowPanel project, sharing the data code (chosen by Rudy).** New
   `crowpanel-dashboard/` next to `home-dashboard/`. The board-independent code moves
   to a shared folder both use. Only drawing and board setup are new. Costs a small
   reshuffle of the LilyGo project.
2. **One project, two boards.** Second build env in `home-dashboard/`. Least
   duplication, but its `main.cpp` is full of LilyGo-only parts (screen driver,
   GT911 touch, battery ADC), so it needs heavy untangling. Not chosen.
3. **Copy the project and adapt.** Quickest start, but two copies of the fetch code
   drift apart and every fix is made twice. Not chosen.

## Code layout (approach 1)

```
shared/                        lib_extra_dirs = ../shared in both platformio.ini
  homemodel/                   moved from home-dashboard/lib/homemodel (unchanged):
                               home_model, sleep_state, battery
  homefetch/                   new, Arduino-only, board-independent:
    http_fetch.{h,cpp}         moved from home-dashboard/src
    fetch.{h,cpp}              fetchWaste/Weather/EnergyZero/Prices/Wan and the
                               "what is due this wake" logic, lifted from
                               home-dashboard/src/main.cpp
home-dashboard/                LilyGo: keeps ui.cpp, its fonts, battery, touch, push()
crowpanel-dashboard/
  platformio.ini, boards/?     esp32-s3-devkitc-1 + qio_opi, 8 MB; GxEPD2, Adafruit GFX,
                               ArduinoJson 7
  src/main.cpp                 wake, WiFi, call homefetch, draw, sleep
  src/ui.{h,cpp}               the layout below, drawing into a GFX canvas
  src/fonts/*.h, src/icons.h   1-bit, generated
  src/config.h, secrets.example.h
  tools/fonts/, tools/icons/, tools/preview/
  README.md
```

- `homefetch` must not include either project's `config.h`. Settings it needs
  (RD4 address, weather location, UniFi host, API key) come in as a struct the
  project's `main.cpp` fills from its own `config.h`/`secrets.h`.
- `homefetch` works on `home::SavedState`, which keeps its LilyGo battery and sleep
  fields; the CrowPanel holds it in RAM and leaves those at their defaults.
- Host tests stay where they are (`home-dashboard/test`), pointed at the shared
  folder. Both projects' `env:native` can run them.

## Layout (792×272)

Three columns with 1 px vertical lines between them (Claude's call; easy to drop).

```
┌────────────┬────────────────────────────┬──────────────────┐
│ VANDAAG    │ WOENSDAG 17 DECEMBER       │ €0,28            │
│ Papier     │                            │ €0,21 – €0,37    │
│────────────│   ☁☁☁☁                     │ - - - - - - - - -│
│ DONDERDAG  │  ☁☁☁☁☁☁      8°            │ ▂▃▅▇█▆▃▂▁▂▃▅▆▇▅▃ │
│ Restafval  │   ☁☁☁☁                     │ ▂▃▅▇█▆▃▂▁▂▃▅▆▇▅▃ │
│────────────│                            │                  │
│ ZATERDAG   │ Kerkrade · 3° tot 9°       │ 15:00 19:00 23:00│
│ GFT        │ bijgewerkt: 14:02          │                  │
└────────────┴────────────────────────────┴──────────────────┘
  0 … ~212           ~212 … ~544              ~544 … 792
```

- **Agenda (left, ~212 px):** 3 days (LilyGo has 5), ~90 px per row. Day heading
  small caps-style (first day bold, others light, as on the LilyGo), pickup in big
  bold, divider between rows. Coming pickup in the black box, label VANDAAG/MORGEN
  as on the LilyGo. Several pickups that don't fit: first one plus "+N".
  "Geen ophaaldagen" when the calendar is empty.
- **Middle (~332 px), weather first (Rudy: "a large icon with a large temperature,
  the rest smaller"):**
  - top line: the full date, e.g. "WOENSDAG 17 DECEMBER", medium bold;
  - centre: weather icon about 128–140 px (even size) and the current temperature in
    digits about 100–110 px high, side by side, as big as the column allows;
  - bottom: "Kerkrade · 3° tot 9°" and under it "bijgewerkt: 14:02", both small.
  - "Geen weerdata" in place of icon and temperature when there's none.
  - The internet badge (same texts and rules as the LilyGo) goes over the date line
    at the top of this column, only when something is wrong.
- **Prices (right, ~248 px):** current price big and bold, "€0,21 – €0,37" under it,
  dashed line at the highest price, then the chart: 64 quarters × 3 px (2 px bar,
  1 px gap) = 192 px. Current quarter black; others drawn as a 50% checker pattern
  (the panel has no gray; Claude's call). Negative prices below a zero line. Hour
  labels every 4 hours (every 3 doesn't fit at this width; Claude's call). "nog
  niet bekend" in the empty part when data stops early; "Energieprijzen niet
  beschikbaar" when there are none.
- **Messages** ("Verbinden...", "Geen verbinding"): centred, like the LilyGo.

Pixel positions are the builder's, from previews; the proportions above are the brief.
Rudy reviews preview PNGs before the dashboard firmware is flashed.

## Fonts and icons

- Roboto Condensed (Bold, Light) like the LilyGo, Apache 2.0.
- New generator `crowpanel-dashboard/tools/fonts/`: Python + freetype-py writing
  Adafruit `GFXfont` headers. Size given in **pixels** (`set_pixel_sizes`), glyphs
  loaded with hinting for monochrome (`FT_LOAD_TARGET_MONO`) and rendered 1-bit, so
  stems land on whole pixels. Code points: ASCII, ° · – €, as on the LilyGo.
  Digits-only big font for the temperature.
- Each text style is its own font file at its own size. A list of sizes, one line
  per use, lives in the generator script (as `make-fonts.sh` does now).
- Weather icons: the same Lucide SVGs, rendered at the exact size and thresholded
  to 1 bit, with the stroke width set so lines are a whole number of pixels
  (≥ 3 px). Extend `tools/icons/render.js`/`to_header.py` or copy them; builder's call.

## Behaviour

Always on (USB), one tick per minute on the minute (Rudy):
- **Every minute:** read the UniFi health (the badge can show within a minute),
  redraw the screen with a **partial refresh** (no black flash; "bijgewerkt"
  changes every minute).
- **Fetching** stays as on the LilyGo, so the APIs aren't asked more than needed:
  prices every quarter (1 minute past), weather hourly, waste daily with retries.
  Last good data stays in RAM; reconnect WiFi when it drops.
- **Full refresh** (short flash) once an hour on the hour, to clear the ghosting
  partial refreshes leave behind (Claude's call; GxEPD2 can't partial-refresh
  forever on SSD1683).
- **MENU button (IO2):** refetch everything and do a full refresh (Claude's pick of
  the five buttons; README says which).
- The partial refresh needs the panel to keep its previous image, so the panel is
  never powered off (IO7 stays HIGH) between ticks.

## Verification

- **First step, before any layout work (Claude's call):** a small throwaway sketch
  that sets IO7 HIGH and draws a frame, a line across the seam at x 396, and text in
  each corner through `GxEPD2_579_GDEY0579T93`. Rudy flashes it and sends a photo.
  This settles the driver (or the switch to Elecrow's), orientation and the seam
  before the drawing code and preview shim are built on it.
- Host: existing 50 tests pass from the shared folder; LilyGo previews identical
  to before the move (compare PNG hashes).
- Host previews for the CrowPanel: GFX canvas on the host, same scenarios as the
  LilyGo previews (normal, evening before pickup, no prices, EnergyZero fallback,
  short prices, Odido offline, KPN offline). Rudy approves these.
- Board: both projects compile (Rudy's Mac). Rudy flashes the CrowPanel and checks
  the panel, the button, the minute ticks and the hourly full refresh, and flashes the LilyGo once to
  check one wake cycle after the code move.

## Left to the builder

Exact pixel positions and font sizes within the brief; whether `boards/` needs a
custom JSON or `esp32-s3-devkitc-1` with overrides is enough; how the host preview
shims Adafruit GFX; the GxEPD2 version (latest 1.6.x).
