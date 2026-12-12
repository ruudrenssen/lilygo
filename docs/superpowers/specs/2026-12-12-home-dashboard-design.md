# Home dashboard: design

Date: 2026-12-12 · Board: LilyGo T5 4.7" V2.3 ESP32-S3 (960×540, 16 grays, GT911 touch)

## Intent

An always-on e-paper screen in the house (Dutch labels) that answers at a glance:
what's on the next few days (for now: which bin goes out), what the weather is in
Kerkrade today, when electricity is cheap in the next 12 hours, and whether one of
the two internet lines is down. Layout follows Rudy's sketch.

## Goals

- One screen, readable from a few metres, no interaction needed.
- Data sources:
  - **Waste pickups** (RD4) for postcode 6466 GW, huisnummer 36.
  - **Weather** for Kerkrade (50.8579, 6.0092) from Open-Meteo.
  - **Electricity price**, next 12 hours in quarter-hours, from dynamisch-tarief.nl.
  - **Internet status** for Odido (main) and KPN (backup) from the UniFi gateway.
- A connection going down shows within about a minute.
- Keeps showing the last good data when a source fails, and says how old it is.

## Non-goals (v1)

- Birthdays from a CSV. Postponed by Rudy, but the agenda model must accept other
  event kinds later without a rewrite.
- Battery operation. The board runs on USB. The refresh interval stays a setting so
  battery/deep sleep can be added later.
- Touch interaction beyond "tap to refresh now".
- Sharing code with `truenas-dashboard/` (may come later if a third screen appears).

## Anti-goals

- Committing the UniFi API key or WiFi password. Secrets live only in the
  git-ignored `src/secrets.h`; firmware never logs them.
- A screen that looks fine while silently showing stale data.
- A badge that cries wolf: availability percentages are 24 h averages and must not
  trigger the alert.

## Constraints

- Board, toolchain and libraries as in `truenas-dashboard/`: PlatformIO env `t5-s3`,
  LilyGo-EPD47 pinned esp32s3 commit, ArduinoJson 7, SensorLib for GT911, PSRAM
  required. Copy `boards/T5-ePaper-S3.json`.
- TLS needs `SET_LOOP_TASK_STACK_SIZE(16 * 1024)` (found on hardware earlier).
- Full refresh flashes the panel; keep full redraws to every 15 minutes plus
  event-driven redraws (connection change, date change, tap).
- Bundled LilyGo fonts are ASCII only. "€" and the large date digits need new
  font files generated with LilyGo's `fontconvert.py` (or draw "€" as a glyph).
- The UniFi gateway (192.168.1.1) uses a self-signed certificate: TLS without
  certificate verification, same as the TrueNAS client.
- Rudy does not want Claude to see secrets. Rudy fills in `secrets.h` and flashes;
  debugging goes through serial output Rudy pastes.

## Approaches

1. **New PlatformIO project copied from `truenas-dashboard/` (chosen).** Board
   fetches all four sources directly. Pure logic in a host-testable library;
   desktop preview renders PNGs. Fastest, reuses code proven on this board; costs
   some duplication of WiFi/screen code.
2. Extract a shared base (WiFi, clock, fonts, preview) first, then build on it.
   Cleaner for many screens, but reworks the TrueNAS dashboard before anything new.
3. A service on the TrueNAS fetches everything and serves the board a rendered
   screen. Easy to tweak, keeps the key off the board, but the screen depends on the
   NAS and there are two things to maintain.

Rudy picked 1 on 2026-12-12.

## Data sources (verified facts)

### Waste: RD4

`GET https://data.rd4.nl/api/v1/waste-calendar?postal_code=6466+GW&house_number=36&house_number_extension=&year=YYYY`
(unofficial; the JSON behind mijn.rd4.nl, used by the Home Assistant Afvalbeheer
plugin). Response: `{ "success": true, "data": { "items": [[ {"type": "...", "date": "YYYY-MM-DD"}, ... ]] } }`.
Types seen: `residual`, `gft`, `paper`, `pmd`, `pruning`, `best_bag`,
`christmas_trees`. Fetch current year, and next year too from December on.
Refresh once a day (e.g. 03:00) and at boot. Postcode and huisnummer go in
`config.h` (not secret).

Dutch labels: residual → Restafval, gft → GFT, paper → Papier, pmd → PMD,
pruning → Snoeiafval, best_bag → BEST-tas, christmas_trees → Kerstbomen. Unknown
types show their raw name.

### Weather: Open-Meteo

`GET https://api.open-meteo.com/v1/forecast?latitude=50.8579&longitude=6.0092&current=temperature_2m,weather_code&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=Europe%2FAmsterdam&forecast_days=1`.
No key. Refresh hourly. WMO weather codes map to about 7 icons (zon, half
bewolkt, bewolkt, mist, regen, sneeuw, onweer).

### Electricity price: dynamisch-tarief.nl

`GET https://www.dynamisch-tarief.nl/api/stroom/kwartierprijzen?uren=12`. No key;
60 req/min, 1000/h; ETag supported. `prices[]` items have `from`, `till`, `price`
(all-in €/kWh incl. taxes, VAT and average supplier markup). Use `price`.
Timestamps are ISO 8601 local time with offset (e.g. `2026-08-11T14:15:00+02:00`,
per the API docs); parse the offset and compare in UTC, so DST nights work. The list
can be shorter than 12 h (tomorrow not published yet), empty or with null prices
during outages, and `resolution` can be `PT60M` instead of `PT15M`. Refresh every
15 minutes, just after the quarter boundary. Credit line "dynamisch-tarief.nl" is
only required on websites; optional here.

### Internet: UniFi gateway

`GET https://192.168.1.1/proxy/network/api/s/default/stat/health` with header
`X-API-KEY` (confirmed working with Rudy's key). In `data[]`, the entry with
`subsystem == "wan"` has `uptime_stats.WAN` and `uptime_stats.WAN2`, each with
`alerting_monitors[]` carrying `health` ("good" when fine). On Rudy's network:
WAN = Odido (eth4.300, main, active), WAN2 = KPN (eth3, backup). Rule: a line is
**down** when any of its `alerting_monitors` has `health != "good"`, or when its
key is missing from `uptime_stats`. `availability` fields are ignored.
**Not yet verified during a real outage**: UniFi might empty `alerting_monitors`
instead of marking it bad. Treat an empty `alerting_monitors` as down too, and
confirm the rule against a captured response with KPN unplugged (see Fixtures). The mapping
WAN→"Odido", WAN2→"KPN" lives in `config.h`. Poll every 60 s; redraw only when the
up/down state of a line changes.

## Screen

```
┌──────────────────┬──────────────────────────────────────┐
│ Vandaag          │  [⚠ KPN offline]                     │
│  GFT             │  12 dec          (wolk/regen)  6°    │
│ Dinsdag 16 dec   │  ───────          4° / 8°  Kerkrade  │
│  Papier          │                                      │
│ Vrijdag 19 dec   │  ▂▃▂▅▇█▆▃▂…   Nu € 0,25  max € 0,34  │
│  Restafval, PMD  │                                      │
│                  │                  bijgewerkt 20:45    │
└──────────────────┴──────────────────────────────────────┘
```

- **Left column, agenda:** next days that have a pickup, from today, as many as fit
  (expect 4–5). Heading per day: "Vandaag", "Morgen", the weekday name for days in
  the next 7 days, otherwise weekday + date ("Dinsdag 23 dec"). Items under it,
  several on one line if they share the day. Today's items bold. From 18:00 today is
  dropped and "Morgen" leads (that's when the bin goes out). The model is a generic
  list of `{date, kind, label}` events so birthdays can join later. If nothing is
  known: "Geen ophaaldagen bekend".
- **Date:** big day number + short Dutch month ("12 dec"), underline as in sketch.
- **Connection badge** (above/next to the date): hidden when both lines are up.
  KPN down → "⚠ KPN offline" (outlined). Odido down → "⚠ Odido offline, via KPN"
  (black, inverted). Both down → "⚠ Geen internet" (black). If the gateway itself can't be reached: "⚠ Router onbereikbaar".
- **Weather:** large icon for today's weather code, current temperature in big
  digits, min/max small, "Kerkrade" below.
- **Price chart:** one bar per quarter (up to 48), baseline at 0, current quarter
  marked (solid black bar or a marker line), dotted max line with its value.
  Labels "Nu € 0,25" and "max € 0,34" (Dutch decimal comma, 2 decimals). Negative
  all-in prices are possible but rare: bars go below the baseline. If fewer than 12 h
  are available, draw what there is.
- **Footer:** small "bijgewerkt HH:MM". A source whose last good data is older than
  2× its refresh interval gets its age shown next to it (e.g. "weer van 14:00").

## Behaviour

- Boot: connect WiFi, NTP (Europe/Amsterdam), fetch all, full redraw.
- Every 15 min (aligned to :00/:15/:30/:45 + ~1 min): fetch prices (and weather if
  due), full redraw.
- Every 60 s: poll UniFi; redraw immediately if a line's state changed.
- Midnight: redraw (date, agenda). 18:00: redraw (agenda switch to "Morgen").
- Daily 03:00 and boot: fetch RD4.
- Tap anywhere or the IO21 button: refresh all now.
- Each source fails independently; its last good data is kept in RAM.
- WiFi loss: retry; show nothing new until back (the badge is about the ISP lines,
  not the board's WiFi; board WiFi loss shows in the footer).

## Fixtures

The cloud sandbox can't reach rd4, Open-Meteo, dynamisch-tarief or the gateway.
First plan step: a small script `tools/capture.sh` that Rudy runs on the Mac. It
fetches all four sources into `test/fixtures/` (reads the UniFi key with
`read -s`; the responses contain no secrets), plus one UniFi capture with KPN
unplugged. Parsers and tests are written against those files.

## Code layout (in the builder's hands, suggested)

`home-dashboard/` next to `truenas-dashboard/`, same structure: `platformio.ini`,
`boards/`, `src/` (main, per-source HTTP clients, ui), `lib/homemodel/` (pure C++:
JSON parsing for all four sources, agenda selection, WAN state rule, chart scaling,
Dutch date/number formatting), `test/` (Unity, `pio test -e native`, fixtures taken
from the real responses), `tools/preview/` (render PNGs of normal, KPN offline,
Odido offline, short price list, no-data states). README with setup and the UniFi
key steps. Add a row to the root README.

## Settled by Claude (Rudy can override)

- Weather shows current temperature big, min/max small.
- 18:00 switch-over to "Morgen".
- Badge wording and styling above.
- Price shown with 2 decimals and a comma; bars from 0.
- UniFi key goes in `secrets.h` as `UNIFI_API_KEY`; host in `secrets.h` too.

## Left to the builder

Exact pixel layout and font sizes, icon artwork, HTTP client choice
(`HTTPClient` + `WiFiClientSecure` is enough), ArduinoJson filters to keep RD4
parsing light, how fixtures are stored.
