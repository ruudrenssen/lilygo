# Home Dashboard Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A Dutch always-on e-paper home dashboard (waste pickups, weather, 12 h power prices, Odido/KPN status) on the LilyGo T5 4.7" S3.

**Architecture:** New PlatformIO project `home-dashboard/`, copied from `truenas-dashboard/`. All parsing and decisions live in a pure C++ library `lib/homemodel/` (host-tested with Unity, fixtures from real responses). `src/` holds the HTTPS fetchers, scheduler and the framebuffer UI; `tools/preview/` renders the UI to images on the host.

**Tech Stack:** PlatformIO `espressif32@6.12.0`, Arduino, LilyGo-EPD47 (pinned commit), ArduinoJson 7, SensorLib 0.3.1, `HTTPClient` + `WiFiClientSecure`, Unity (`pio test -e native`).

**Spec:** `docs/superpowers/specs/2026-12-12-home-dashboard-design.md`

## Global Constraints

- PSRAM required; env `t5-s3` with the same build flags and pinned LilyGo-EPD47 commit `50224221fb81a8fcf9068532374b775af84a38d4` as `truenas-dashboard/platformio.ini`.
- `SET_LOOP_TASK_STACK_SIZE(16 * 1024);` in `main.cpp` (TLS needs it).
- Secrets only in git-ignored `src/secrets.h`: `WIFI_SSID`, `WIFI_PASSWORD`, `UNIFI_HOST` (default `"192.168.1.1"` in the example), `UNIFI_API_KEY`. Never log the key or password.
- `config.h` (committable): `RD4_POSTCODE "6466 GW"`, `RD4_HOUSE_NUMBER "36"`, `RD4_HOUSE_EXT ""`, `WEATHER_LAT 50.8579`, `WEATHER_LON 6.0092`, `WEATHER_PLACE "Kerkrade"`, `WAN1_NAME "Odido"`, `WAN2_NAME "KPN"`, `REFRESH_MINUTES 15`, `WAN_POLL_SECONDS 60`, `TIMEZONE "CET-1CEST,M3.5.0,M10.5.0/3"`.
- TLS to all hosts without certificate verification (`setInsecure()`), like the TrueNAS client.
- All on-screen text Dutch. Prices `€ 0,25` (2 decimals, comma). Dates `12 dec` (lowercase 3-letter months: jan feb mrt apr mei jun jul aug sep okt nov dec). Weekdays: Maandag Dinsdag Woensdag Donderdag Vrijdag Zaterdag Zondag.
- Rudy runs everything that needs his network or his secrets; Claude never reads `secrets.h`.

## Review Focus

1. **Price list short, empty, null prices, or `PT60M`** → chart draws what exists (or "Geen prijzen"), no crash, "Nu" uses the interval containing now. Tests in Task 4.
2. **DST nights** → `from` offsets parsed, comparisons in UTC; the 25-hour/23-hour day doesn't shift "Nu". Test in Task 4.
3. **Year rollover** → in December, January pickups appear (fetch next year too) and day headings across 31 dec → 1 jan are right. Tests in Tasks 2 and 3.
4. **Gateway unreachable or key rejected (401/403)** → "Router onbereikbaar", never "Geen internet" and never a hidden badge. Test in Task 6.
5. **A source failing for hours** → its last data stays, with its age shown in the footer. Test in Task 7.

---

### Task 1: Project scaffold and real fixtures

**Files:**
- Create: `home-dashboard/platformio.ini`, `home-dashboard/boards/T5-ePaper-S3.json` (copy), `home-dashboard/.gitignore` (copy), `home-dashboard/src/config.h`, `home-dashboard/src/secrets.example.h`, `home-dashboard/lib/homemodel/home_model.h`, `home-dashboard/lib/homemodel/home_model.cpp`, `home-dashboard/test/test_model/test_model.cpp`, `home-dashboard/tools/capture.sh`, `home-dashboard/test/fixtures/*.json`

**Interfaces:**
- Produces: namespace `home`; `bool home::loadFixture(const char *name, JsonDocument &doc)` (test helper only, in `test_model.cpp`, reads `test/fixtures/<name>`).

- [ ] **Step 1:** Copy `platformio.ini` from `truenas-dashboard/`, drop `links2004/WebSockets`, update the header comments. Keep `[env:native]`.
- [ ] **Step 2:** Write `tools/capture.sh` (bash, `set -euo pipefail`). It writes into `test/fixtures/`: `rd4_<year>.json` for the current and next year, `weather.json`, `prices.json` (`uren=12`), `unifi_health.json` (asks for the key with `read -s`, sends it as `X-API-KEY`, with `curl -sk`). `./tools/capture.sh outage` writes `unifi_health_kpn_down.json` instead. URLs as in the spec.
- [ ] **Step 3:** Until Rudy has run it, hand-write the fixtures from the spec's documented shapes. Use the WAN/WAN2 sample Rudy pasted in the thread for `unifi_health.json`. For `unifi_health_kpn_down.json`, use WAN2 with `alerting_monitors: []`. Add `test/fixtures/README.md` saying which files are hand-made.
- [ ] **Step 4:** Add a smoke test, `test_fixtures_load`, that loads each fixture and asserts it deserializes.
- [ ] **Step 5:** Run `pio test -e native`. Expected: 1 test PASS. (In the cloud sandbox, use the manual g++ + Unity route from project memory if pio can't reach its registry.)
- [ ] **Step 6:** Commit with the message "home-dashboard: scaffold, capture script, fixtures".
- [ ] **Step 7 (Rudy):** On the Mac, run `tools/capture.sh`. Then unplug KPN for 1 minute and run `tools/capture.sh outage`. Commit the real fixtures, replacing the hand-made ones. Rerun the tests. If the outage capture contradicts the "empty list = down" rule, fix the Task 6 rule before Task 6.

### Task 2: Dates and Dutch formatting

**Files:** Modify `lib/homemodel/home_model.{h,cpp}`, test in `test/test_model/test_model.cpp`

**Interfaces:**
- Produces:
  - `struct Ymd { int y, m, d; };`, `int32_t daysFromCivil(Ymd)`, `Ymd civilFromDays(int32_t)`, `int weekday(Ymd)` (0 = Maandag … 6 = Zondag)
  - `bool parseYmd(const char *s, Ymd &out)` for `"YYYY-MM-DD"`
  - `void dayHeading(Ymd day, Ymd today, char *buf, size_t len)`
  - `void shortDate(Ymd, char *buf, size_t len)` returns `"12 dec"`
  - `void formatEuro(float, char *buf, size_t len)` returns `"€ 0,25"`, and `"-€ 0,03"` for negatives
  - `bool parseIsoUtc(const char *s, int64_t &epochUtc)` for `YYYY-MM-DDTHH:MM:SS(+HH:MM|Z)`

- [ ] **Step 1: Write the failing tests.**
  - `dayHeading` with today = 2026-12-12 (a Saturday): same day gives `"Vandaag"`. 2026-12-13 gives `"Morgen"`. 2026-12-16 gives `"Woensdag"`. 2026-12-18 gives `"Vrijdag"` (6 days ahead is still within the week). 2026-12-19 gives `"Zaterdag 19 dec"` (7 days ahead, so it gets a date). 2026-12-23 gives `"Woensdag 23 dec"`. With today = 2026-12-31, 2027-01-01 gives `"Morgen"`.
  - `shortDate({2026,3,5})` gives `"5 mrt"`.
  - `formatEuro`: 0.254f gives `"€ 0,25"`, 0.0f gives `"€ 0,00"`, -0.031f gives `"-€ 0,03"`.
  - `parseIsoUtc("2026-10-25T02:15:00+02:00")` gives 1792887300 and `"2026-10-25T02:15:00+01:00"` gives 1792890900. Check both values with `date -d` before you commit them. A string with `"Z"` parses too, and `"garbage"` returns false.
- [ ] **Step 2:** Run the tests. Expected: FAIL (undefined).
- [ ] **Step 3:** Implement. Use Howard Hinnant's `days_from_civil` and `civil_from_days` algorithms. The rule is: within the week means 2 to 6 days ahead.
- [ ] **Step 4:** Run the tests. Expected: PASS.
- [ ] **Step 5:** Commit with the message "home-dashboard: dates and Dutch formatting".

### Task 3: Waste pickups and agenda selection

**Interfaces:**
- Consumes: `Ymd`, `parseYmd`, `daysFromCivil` (Task 2)
- Produces:
  - `enum class EventKind { Waste };` (birthdays go here later)
  - `struct Event { Ymd day; EventKind kind; char label[24]; };`
  - `struct Agenda { Event events[160]; size_t count = 0; void clear(); };`
  - `const char *wasteLabel(const char *rd4Type)`
  - `bool parseRd4(JsonVariantConst doc, Agenda &into)`: appends, keeps events sorted by day, and returns false when `success` isn't true
  - `struct AgendaDay { Ymd day; const Event *items[4]; size_t itemCount; };`
  - `size_t selectDays(const Agenda &, Ymd today, int hour, AgendaDay *out, size_t maxDays)`

- [ ] **Step 1: Write the failing tests.**
  - `parseRd4` on `rd4_<year>.json` gives count > 0 and sorted days, and every label is non-empty.
  - Labels: residual gives Restafval, gft gives GFT, paper gives Papier, pmd gives PMD, pruning gives Snoeiafval, best_bag gives BEST-tas, christmas_trees gives Kerstbomen, and `"sloop"` gives `"sloop"` back.
  - `{"success":false}` returns false.
  - `selectDays` with a hand-built agenda: pickups on 12, 16 (two types) and 19 Dec, hour 10, maxDays 5, gives 3 days, the 16th with 2 items. At hour 18, the 12th is dropped. At hour 17, it is kept. A pickup on 2027-01-02 is returned when today is 2026-12-30.
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement. Use an ArduinoJson filter on `data.items` so the full year stays small. Group events by day in `selectDays`.
- [ ] **Step 4:** Run the tests. Expected: PASS.
- [ ] **Step 5:** Commit with the message "home-dashboard: RD4 waste agenda".

### Task 4: Electricity prices

**Interfaces:**
- Consumes: `parseIsoUtc`
- Produces:
  - `struct PricePoint { int64_t fromUtc, tillUtc; float price; bool valid; };`
  - `struct PriceSeries { PricePoint points[48]; size_t count = 0; };`
  - `bool parsePrices(JsonVariantConst, PriceSeries &)`: keeps up to 48 entries, sets `valid = false` for null prices, and returns false only for a wrong shape
  - `int currentIndex(const PriceSeries &, int64_t nowUtc)`: returns -1 if none
  - `bool priceMax(const PriceSeries &, float &max, size_t &idx)`

- [ ] **Step 1: Write the failing tests.**
  - The fixture parses with count ≤ 48.
  - An inline JSON with 3 points, of which the middle one is null: count 3, `points[1].valid == false`, and `priceMax` ignores it.
  - `"prices": []` gives count 0, `currentIndex` returns -1, and `priceMax` returns false.
  - A `PT60M` sample with 2 hourly points: `currentIndex` at 30 minutes into the second point returns 1.
  - DST: points from `2026-10-25T02:45:00+02:00` and `2026-10-25T02:00:00+01:00` are different instants, and `currentIndex` picks the right one for each.
- [ ] **Step 2:** Run the tests. Expected: FAIL.
- [ ] **Step 3:** Implement.
- [ ] **Step 4:** Run the tests. Expected: PASS.
- [ ] **Step 5:** Commit with the message "home-dashboard: price series".

### Task 5: Weather

**Interfaces:**
- Produces:
  - `enum class WeatherIcon { Zon, HalfBewolkt, Bewolkt, Mist, Regen, Sneeuw, Onweer, Onbekend };`
  - `WeatherIcon iconForWmo(int code)`
  - `struct Weather { bool valid = false; float now, min, max; WeatherIcon icon; };`
  - `bool parseWeather(JsonVariantConst, Weather &)`: takes the temperature from `current`, and the icon, min and max from `daily[0]`

- [ ] **Step 1: Write the failing tests.**
  - The fixture parses with `valid` true.
  - `iconForWmo`: 0 gives Zon, 1 and 2 give HalfBewolkt, 3 gives Bewolkt, 45 and 48 give Mist, 51–67 and 80–82 give Regen, 71–77 and 85–86 give Sneeuw, 95–99 give Onweer, 42 gives Onbekend.
- [ ] **Steps 2–5:** Run the tests and see them fail, implement, see them pass, then commit with the message "home-dashboard: weather".

### Task 6: Internet status

**Interfaces:**
- Produces:
  - `enum class LineState { Up, Down, Unknown };`
  - `struct WanStatus { bool reachable = false; LineState wan1 = LineState::Unknown, wan2 = LineState::Unknown; };`
  - `bool parseWanHealth(JsonVariantConst, WanStatus &)`: finds `subsystem == "wan"` and reads `uptime_stats.WAN` and `.WAN2`. A line is Down when its key is missing, its `alerting_monitors` is empty or missing, or any monitor has `health != "good"`. `availability` is ignored.
  - `enum class Badge { None, BackupDown, MainDown, BothDown, RouterUnreachable };`
  - `Badge badgeFor(const WanStatus &)`
  - `void badgeText(Badge, const char *wan1Name, const char *wan2Name, char *buf, size_t len)`

- [ ] **Step 1: Write the failing tests.**
  - `unifi_health.json` gives both lines Up and Badge None.
  - `unifi_health_kpn_down.json` gives wan2 Down and Badge BackupDown, with the text `"KPN offline"`.
  - Inline JSON where WAN has one monitor with `"health":"bad"` gives MainDown, with the text `"Odido offline, via KPN"`.
  - Both down gives BothDown, with the text `"Geen internet"`.
  - `reachable = false` gives RouterUnreachable, with the text `"Router onbereikbaar"`.
  - JSON without a `wan` subsystem makes `parseWanHealth` return false.
- [ ] **Steps 2–5:** Run the tests and see them fail, implement, see them pass, then commit with the message "home-dashboard: WAN status".

### Task 7: Freshness and redraw decisions

**Interfaces:**
- Produces:
  - `enum class Source { Waste, Weather, Prices, Wan };`
  - `struct Freshness { int64_t lastOkUtc[4] = {0}; };`
  - `int64_t staleAfter(Source)`: Waste 2 days, Weather 2 h, Prices 30 min, Wan 3 min (seconds)
  - `bool isStale(const Freshness &, Source, int64_t nowUtc)`: true if never fetched
  - `int32_t screenKey(Ymd today, int hour)`: returns `daysFromCivil(today) * 2 + (hour >= 18)`. Redraw when it changes.

- [ ] **Step 1: Write the failing tests.**
  - Weather fetched 2 h 1 min ago is stale, and 1 h 59 min ago is not.
  - A source that was never fetched is stale.
  - `screenKey` differs between 17:59 and 18:00 and across midnight, and is the same at 10:00 and 17:00.
- [ ] **Steps 2–5:** Run the tests and see them fail, implement, see them pass, then commit with the message "home-dashboard: freshness rules".

### Task 8: Screen rendering and preview

**Files:**
- Create: `src/ui.h`, `src/ui.cpp`, `src/fonts/*.h`, `src/icons.{h,cpp}`, and `tools/preview/` (copied from truenas-dashboard, adapted)
- Create: `docs/preview-*.png`

**Interfaces:**
- Consumes: everything from Tasks 2–7
- Produces:
  - `struct ScreenData { Ymd today; int hour; char updated[8]; const Agenda *agenda; const Weather *weather; const PriceSeries *prices; int64_t nowUtc; WanStatus wan; Freshness fresh; bool wifiOk; };`
  - `void ui::renderHome(uint8_t *fb, const ScreenData &)`
  - `void ui::renderMessage(uint8_t *fb, const char *title, const char *detail)`

- [ ] **Step 1:** Generate fonts with LilyGo-EPD47 `scripts/fontconvert.py`, using Roboto (or another open font). The sizes are about 12, 18, 32 and 96 for the big date and temperature digits. Include ASCII and U+20AC €. Use the UTF-8 text path. Do not run text through the old `ascii()` filter.
- [ ] **Step 2:** Draw the layout from the spec's sketch. The left agenda column is about 300 px wide with a divider line. On the right are the badge, the date with underline, the weather (an icon of about 160 px drawn with fill/line primitives, the temperature with "°", min/max, and the place), the price chart (up to 48 bars, the current bar solid black and the others gray, a dotted max line, and "Nu …" and "max …" labels, with "Geen prijzen" when empty), and the footer (`bijgewerkt HH:MM`, plus `"<bron> van HH:MM"` for each stale source, and "Geen WiFi" when `!wifiOk`). Badge styles follow the spec: BackupDown is outlined and the others are black with white text.
- [ ] **Step 3:** Preview scenarios in `tools/preview/preview.cpp`: normal, KPN offline, Odido offline, geen internet, router onbereikbaar, only 5 h of prices, no prices, empty agenda, evening (hour 19), and stale weather. Each scenario writes a PNG.
- [ ] **Step 4:** Run `tools/preview/build.sh`. Expected: one image per scenario. Look at each one and check that no text overlaps and everything fits in 960×540.
- [ ] **Step 5:** Commit the code and `docs/preview-normal.png` and `docs/preview-kpn-offline.png`, with the message "home-dashboard: screen and preview".

### Task 9: Firmware: fetchers, scheduler, README

**Files:** Create `src/main.cpp`, `src/http_fetch.{h,cpp}`, `home-dashboard/README.md`. Modify the root `README.md`.

**Interfaces:**
- Consumes: Tasks 2–8
- Produces: `bool httpGetJson(const char *url, const char *apiKeyHeader /*nullable*/, JsonDocument &doc, JsonDocument *filter, char *err, size_t errLen)` (HTTPS, `setInsecure()`, 10 s timeout, `X-API-KEY` header when given)

- [ ] **Step 1:** Write `main.cpp`, starting from truenas-dashboard's `setup()`, touch, button and WiFi code. Set it up as follows:
  - At boot: fetch everything.
  - In `loop()`, run each fetcher when it is due. Waste runs at boot and daily at 03:00, for the current year plus the next year in December. Weather runs hourly. Prices run every `REFRESH_MINUTES`, at quarter boundaries plus 60 s. The WAN check runs every `WAN_POLL_SECONDS`.
  - Do a full redraw when prices refresh, when the WAN badge changes, when `screenKey` changes, or on a tap or the IO21 button (which also refetches everything).
  - When a fetch fails, keep the old data and log `[source] failed: <reason>` without any secrets.
  - Treat an HTTP status other than 200 from UniFi as `reachable = false`.
- [ ] **Step 2:** Compile-check `pio run -e t5-s3`, or use the manual toolchain from project memory in the sandbox. Expected: builds with no warnings from the new code.
- [ ] **Step 3:** Write the README with what it shows, how to create the UniFi API key (UniFi Network → Settings → Control Plane → Integrations), `cp src/secrets.example.h src/secrets.h`, build/flash, `tools/capture.sh`, and the preview image. Add a row to the root README.
- [ ] **Step 4:** Commit with the message "home-dashboard: firmware".
- [ ] **Step 5 (Rudy, on hardware):** Flash it and check the serial log for all four sources reporting `ok`. Unplug KPN and check that the badge appears within about 1 minute and disappears after you plug it back in. Paste the serial output if anything is off.
