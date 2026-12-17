# CrowPanel 5.79" home dashboard — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The home dashboard (waste calendar, weather, prices, internet badge) on the CrowPanel 5.79" (792×272 b/w) in three columns, crisp 1-bit fonts, redrawn every minute, sharing its data code with the LilyGo dashboard.

**Architecture:** `home-dashboard/lib/homemodel` moves to `shared/homemodel`; the fetch functions in `home-dashboard/src/main.cpp` plus `http_fetch` move to a new `shared/homefetch` library driven by a settings struct. Both projects use `lib_extra_dirs = ../shared`. The new `crowpanel-dashboard/` has its own drawing code on `Adafruit_GFX` (GxEPD2 on the board, `GFXcanvas1` on the host for previews), generated 1-bit fonts and icons, and an always-on minute loop.

**Tech Stack:** PlatformIO `espressif32@6.12.0` (Arduino-ESP32 2.0.x), GxEPD2 1.6.x (`GxEPD2_579_GDEY0579T93`), Adafruit GFX, ArduinoJson 7, Unity host tests, Python 3 + freetype-py + Pillow, Node + Playwright for icons.

**Spec:** `docs/superpowers/specs/2026-12-17-crowpanel-dashboard-design.md`

## Global Constraints

- Panel pins: SCK 12, MOSI 11, CS 45, DC 46, RST 47, BUSY 48. **IO7 HIGH before any SPI, and it stays HIGH** (partial refresh needs the panel's previous image).
- MCU: ESP32-S3-WROOM-1-N8R8, `board_build.arduino.memory_type = qio_opi`, 8 MB flash, `-DBOARD_HAS_PSRAM`.
- Screen 792×272, 1 bit. No gray, no dithered text, no font or icon scaling (`setTextSize` stays 1).
- Fonts: Roboto Condensed Bold/Light, generated at an exact **pixel** size with mono hinting; code points ASCII 32–126, U+00B0 °, U+00B7 ·, U+2013 –, U+20AC €.
- Columns: agenda 0…~212, middle ~212…~544, prices ~544…792, 1 px vertical lines between.
- Every minute on the minute: WAN check + partial refresh. Full refresh on the hour, at the first draw, and after the MENU button (IO2). Prices fetched at 1 minute past each quarter, weather hourly, waste daily with 10-min retries.
- Dutch texts as on the LilyGo: `VANDAAG`, `MORGEN`, `Geen ophaaldagen`, `Geen weerdata`, `nog niet bekend`, `Energieprijzen niet beschikbaar`, `bijgewerkt: HH:MM`, `Verbinden...`, `Geen verbinding`, badge texts from `home::badgeText`.
- Secrets only in git-ignored `src/secrets.h`; never logged. Claude never reads Rudy's `secrets.h`.
- LilyGo: its 50 host tests pass and its preview PNGs are byte-identical before and after the move; serial messages unchanged.

## Review Focus

1. **WiFi drops for a while (router reboot).** Expected: the screen keeps ticking every minute with the last data and a current "bijgewerkt"; WiFi reconnects by itself; the badge only shows from UniFi results, not from the board's own WiFi loss. Pinned by `test_tick_wifi_down_still_redraws` (Task 7).
2. **Midnight.** Expected: date line changes at 00:00, past agenda days drop, waste refetched once. Pinned by `test_due_waste_on_new_day` (Task 2).
3. **Clock not set yet at power-on.** Expected: "Verbinden..." then "Geen verbinding" if no WiFi/NTP; no fetch scheduling on a 1970 clock. Pinned by `test_tick_without_clock` (Task 7).
4. **DST switch / clock jump.** Expected: exactly one full refresh per local hour, never a burst of full refreshes, never a skipped tick. Pinned by `test_full_refresh_once_per_hour` and `test_clock_jump_back` (Task 7).
5. **Long text: two pickups on one day, "Energieprijzen niet beschikbaar", 3-digit negative temperatures (-12°).** Expected: nothing runs into the next column. Pinned by preview scenarios `two-pickups`, `no-prices`, `frost` with the column-bounds check (Task 6).

---

### Task 0: Panel smoke test (gate)

**Files:**
- Create: `crowpanel-dashboard/tools/panel-test/platformio.ini`, `crowpanel-dashboard/tools/panel-test/src/main.cpp`

- [ ] **Step 1:** `platformio.ini`: env `crowpanel`, `board = esp32-s3-devkitc-1`, `board_build.arduino.memory_type = qio_opi`, `board_upload.flash_size = 8MB`, `-DBOARD_HAS_PSRAM -DARDUINO_USB_CDC_ON_BOOT=1`, `lib_deps = zinggjm/GxEPD2@^1.6.9`.
- [ ] **Step 2:** `main.cpp`: IO7 OUTPUT HIGH, `delay(10)`, `SPI.begin(12, -1, 11, 45)`, `GxEPD2_BW<GxEPD2_579_GDEY0579T93, GxEPD2_579_GDEY0579T93::HEIGHT> display(GxEPD2_579_GDEY0579T93(45, 46, 47, 48))`, `display.init(115200, true, 2, false)`, `setRotation` so the panel is 792 wide. Draw: 1 px frame at the edge, a vertical line at x = 396 (the seam), "TL", "TR", "BL", "BR" in the corners with the default font, then after 5 s a partial-window update of a counter 10 times.
- [ ] **Step 3:** Rudy flashes (`pio run -e crowpanel -t upload` from that folder) and sends a photo plus serial log. Pass: frame complete on all four edges, no gap or double line at the seam, text not mirrored, partial updates without a black flash. If it fails: switch to Elecrow's driver (800×272 buffer, 8 px gap at x 396) and note it in the design before Task 6.
- [ ] **Step 4:** Commit `crowpanel-dashboard: panel smoke test`.

### Task 1: Move homemodel to `shared/`

**Files:**
- Move: `home-dashboard/lib/homemodel/*` → `shared/homemodel/*` (git mv, contents unchanged)
- Modify: `home-dashboard/platformio.ini` (`lib_extra_dirs = ../shared` in both envs), `home-dashboard/tools/preview/build.sh` (`$root/../shared/homemodel`), `home-dashboard/README.md` (where the logic lives)

- [ ] **Step 1:** Before moving, run the LilyGo preview build and save `sha256sum tools/preview/out/*.png` to `/tmp/previews-before.txt`; run the host tests, expect 50 passing.
- [ ] **Step 2:** git mv and the edits above.
- [ ] **Step 3:** Host tests: 50 pass. Previews: `sha256sum` matches `/tmp/previews-before.txt` exactly.
- [ ] **Step 4:** Commit `shared: move homemodel out of home-dashboard`.

### Task 2: What is due at a given time (pure logic)

**Files:**
- Create: `shared/homemodel/schedule.h`, `shared/homemodel/schedule.cpp`
- Modify: `shared/homemodel/sleep_state.h/.cpp` (add `int64_t nextPricesUtc;`, bump `kSavedVersion` to 2; reset sets it to 0)
- Test: `home-dashboard/test/test_schedule/test_schedule.cpp`

**Interfaces:**
- Produces:
  ```cpp
  namespace home {
  struct Due { bool wan, prices, weather, waste; };
  // refreshAll: power-on or button. today/lastWasteDay as daysFromCivil.
  Due dueAt(const SavedState &, int64_t nowUtc, int32_t today, bool refreshAll);
  // After a fetch: updates next*Utc / wasteDue / fresh in `st` the way main.cpp does today.
  void markWaste(SavedState &, int64_t nowUtc, bool ok, bool complete);
  void markWeather(SavedState &, int64_t nowUtc, bool ok);   // ok: next whole hour; else +600 s
  void markPrices(SavedState &, int64_t nowUtc, bool ok);    // next quarter + 60 s either way
  }
  ```
  `wan` is always true. The LilyGo uses the same calls (its wake every 15 min makes `prices` due every wake, as today).

- [ ] **Step 1: Failing tests:** `test_due_everything_on_refresh_all`; `test_due_prices_at_quarter_plus_minute` (12:16:00 due, 12:17 not, 12:31 due); `test_due_weather_hourly` (after `markWeather(ok)` at 12:05 not due until 13:00:00; after failure due at 12:15); `test_due_waste_on_new_day` (lastOk yesterday 23:50 → due at 00:01; once marked ok+complete, not due again that day); `test_due_waste_retry_after_partial` (complete=false → due again ≥ 600 s later); `test_saved_state_version_2` (resetSavedState sets nextPricesUtc 0, valid after seal).
- [ ] **Step 2:** Run, expect fail (missing `schedule.h`).
- [ ] **Step 3:** Implement, lifting the rules from `home-dashboard/src/main.cpp` `setup()`.
- [ ] **Step 4:** All host tests pass (50 + new).
- [ ] **Step 5:** Commit `shared: schedule of what is due`.

### Task 3: `shared/homefetch`, LilyGo switched over

**Files:**
- Move: `home-dashboard/src/http_fetch.{h,cpp}` → `shared/homefetch/`
- Create: `shared/homefetch/fetch.h`, `shared/homefetch/fetch.cpp`, `shared/homefetch/library.json` (`"platforms": "espressif32"` so `env:native` skips it)
- Modify: `home-dashboard/src/main.cpp` (fetch functions removed, uses `Fetcher` + `dueAt`/`mark*`)

**Interfaces:**
- Produces:
  ```cpp
  namespace home {
  struct FetchConfig {
      const char *rd4Postcode, *rd4HouseNumber, *rd4HouseExt;
      double lat, lon; int iconHours;
      const char *unifiHost, *unifiApiKey;
  };
  class Fetcher {
  public:
      Fetcher(const FetchConfig &, SavedState &);
      void restoreAgenda();                 // from SavedState events
      const Agenda &agenda() const;
      bool waste(Ymd today, bool &complete);
      bool weather();
      bool prices(int64_t nowUtc);          // dynamisch-tarief + EnergyZero gap fill
      bool wan();                           // counts failures as today (2 in a row = unreachable)
      void saveAgenda(Ymd today);           // trimAgenda into SavedState
  };
  }
  ```
  Bodies are the current `fetchWaste/fetchWeather/fetchEnergyZero/fetchPrices/fetchWan` moved verbatim, with macros replaced by `FetchConfig` fields. Serial messages unchanged.

- [ ] **Step 1:** Move and adapt. LilyGo `main.cpp` builds a `FetchConfig` from its `config.h`/`secrets.h`.
- [ ] **Step 2:** Host tests still pass; LilyGo previews byte-identical (Task 1 hashes).
- [ ] **Step 3:** Board compile of `home-dashboard` env `t5-s3` on Rudy's Mac (Remote Control in a `/tmp` clone with a dummy `secrets.h` on an `-I` path outside the repo; never touch Rudy's real one). Expected: success.
- [ ] **Step 4:** Commit `shared: homefetch, used by home-dashboard`.

### Task 4: 1-bit font generator

**Files:**
- Create: `crowpanel-dashboard/tools/fonts/gfxfont.py` (generator), `crowpanel-dashboard/tools/fonts/make-fonts.sh` (one line per font), `crowpanel-dashboard/tools/fonts/test_gfxfont.py`
- Generated: `crowpanel-dashboard/src/fonts/*.h`

**Interfaces:**
- Produces: `gfxfont.py <ttf> <name> <px> <ranges>` writing an Adafruit `GFXfont` named `<name>` (header guard, `PROGMEM` bitmaps/glyphs). Python API `make_font(ttf_path, px, ranges) -> (bitmap: bytes, glyphs: list[dict(offset,w,h,xAdvance,xOffset,yOffset)], yAdvance)`.
- Font list (names are what Task 6 includes; sizes are starting points, retuned in Task 6 from previews):
  `CondB13` agenda days (first), `CondL13` agenda days, `CondB24` agenda items / date line, `CondL16` place+min/max, bijgewerkt, price range, `CondB12` chart hours, `CondB32` current price, `DigitsB120` temperature (digits, '-', ' ', °).

- [ ] **Step 1: Failing tests (pytest):** `test_pixels_only_on_or_off` (bitmap bits only, packed MSB-first, `len == ceil(sum(w*h)/8)`-ish per Adafruit packing); `test_exact_pixel_size` (Roboto Condensed Bold at 24 px: 'H' height == round(capHeight·24/unitsPerEm) ± 1, yAdvance == ceil((asc−desc)·24/upm) ± 1); `test_requested_codepoints` (°, ·, –, € present; glyph index = codepoint − first for each range, matching GFXfont's contiguous first..last, so ranges become one contiguous span with empty glyphs in gaps, or the font uses a remap table: builder picks, test pins `€` renders); `test_advance_fits_uint8` (DigitsB120 all xAdvance ≤ 255).
- [ ] **Step 2:** Run, expect fail.
- [ ] **Step 3:** Implement with freetype-py: `face.set_pixel_sizes(0, px)`, `load_char(c, FT_LOAD_RENDER | FT_LOAD_TARGET_MONO)`. Roboto TTFs from googlefonts/roboto release (as in `home-dashboard/tools/fonts/make-fonts.sh`).
- [ ] **Step 4:** Tests pass; run `make-fonts.sh`, headers written.
- [ ] **Step 5:** Commit `crowpanel-dashboard: 1-bit font generator and fonts`.

### Task 5: 1-bit weather icons

**Files:**
- Create: `crowpanel-dashboard/tools/icons/make-icons.sh` (reuses `home-dashboard/tools/icons/render.js` and `svg/`), `crowpanel-dashboard/tools/icons/to_header_1bit.py`
- Generated: `crowpanel-dashboard/src/weather_icons.h`

**Interfaces:**
- Produces: `constexpr int kIconSize` (even, start 136); `extern const uint8_t kIcon_sun[]` … one per `home::WeatherIcon` value except `Onbekend`, same names as the LilyGo header, 1 bit/pixel row-major MSB-first, `kIconSize/8` bytes per row (Adafruit `drawBitmap` format).
- [ ] **Step 1:** Render at `kIconSize` with stroke width chosen so lines come out 3–4 px (`stroke = px_wanted·24/kIconSize`), threshold at 50%.
- [ ] **Step 2:** Check: each array is `kIconSize*kIconSize/8` bytes (static_assert in the header); a contact-sheet PNG `tools/icons/out/sheet.png` for eyeballing.
- [ ] **Step 3:** Commit `crowpanel-dashboard: 1-bit weather icons`.

### Task 6: Screen layout and host previews (gate: Rudy approves PNGs)

**Files:**
- Create: `crowpanel-dashboard/src/ui.h`, `crowpanel-dashboard/src/ui.cpp`, `crowpanel-dashboard/tools/preview/{build.sh,preview.cpp,shim/Arduino.h,...}`
- Output: `crowpanel-dashboard/docs/preview-*.png`, copies in `/mnt/project-files/crowpanel-dashboard/`

**Interfaces:**
- Consumes: `home::*` model (agenda, `selectDays`, `highlightDay`, `dayHeading`, weather, prices helpers, `badgeFor/badgeText`, `formatEuro`); fonts from Task 4; icons from Task 5.
- Produces:
  ```cpp
  namespace crow {
  constexpr int kWidth = 792, kHeight = 272;
  struct ScreenData {                       // ui::ScreenData without battery
      home::Ymd today; int hour = 0, minute = 0; int32_t utcOffsetSec = 3600;
      const home::Agenda *agenda = nullptr; const home::Weather *weather = nullptr;
      const home::PriceSeries *prices = nullptr; int64_t nowUtc = 0;
      home::WanStatus wan; const char *place = "Kerkrade";
      const char *wan1Name = "Odido", *wan2Name = "KPN";
  };
  void renderHome(Adafruit_GFX &, const ScreenData &);   // fills white first
  void renderMessage(Adafruit_GFX &, const char *title, const char *detail);
  }
  ```
- Layout per the spec's Layout section: agenda 3 rows (black box rule, "+N"), middle (date line `WOENSDAG 17 DECEMBER`, icon + temperature as big as fit, `Kerkrade · 3° tot 9°`, `bijgewerkt: 14:02`, badge over the date line), prices (current, range, dashed max line, 64 × 3 px slots with 2 px bars, current black, others 50% checker, zero line when negative, hour labels every 4 h on whole local hours, "nog niet bekend", "Energieprijzen niet beschikbaar"). Day names and months from `home` helpers, upper-cased.

- [ ] **Step 1:** Host shim: fetch `Adafruit_GFX.{h,cpp}`, `gfxfont.h`, `glcdfont.c`, `Adafruit_GrayOLED`-free subset from `raw.githubusercontent.com/adafruit/Adafruit-GFX-Library/<tag>/` (pinned tag, same as the board's lib version), `shim/Arduino.h` + `Print.h` minimal. `preview.cpp` renders into `GFXcanvas1(792, 272)` and writes PNG via a PBM→PNG step.
- [ ] **Step 2: Bounds check in preview.cpp:** for each scenario, render each column alone on a blank canvas (`ui.cpp` exposes `drawAgenda/drawMiddle/drawPrices` in a `crow::detail` namespace) and fail (exit 1) if any black pixel lies outside that column's x-range or outside 0…271.
- [ ] **Step 3:** Scenarios (reuse the LilyGo preview data): `normal`, `evening-before-pickup`, `two-pickups`, `no-prices`, `short-prices`, `energyzero-fallback`, `negative-prices`, `frost` (-12°, min -15°), `no-weather`, `odido-offline`, `kpn-offline`, `message-connecting`.
- [ ] **Step 4:** Tune font sizes/positions until all scenarios pass the bounds check and look balanced; regenerate fonts if sizes change (Task 4 script).
- [ ] **Step 5:** Commit `crowpanel-dashboard: layout and previews`; post the PNGs to Rudy. **Wait for his OK before Task 8 flashing.** Changes he asks for loop back to Step 4.

### Task 7: Minute tick and refresh kind (pure logic)

**Files:**
- Create: `crowpanel-dashboard/lib/crowtick/tick.h`, `crowpanel-dashboard/lib/crowtick/tick.cpp`
- Test: `crowpanel-dashboard/test/test_tick/test_tick.cpp`
- Create: `crowpanel-dashboard/platformio.ini` with `env:native` (`lib_extra_dirs = ../shared`, ArduinoJson) and `env:crowpanel` (as Task 0 plus `bblanchon/ArduinoJson@^7.4.2`, `adafruit/Adafruit GFX Library`, `lib_extra_dirs = ../shared`)

**Interfaces:**
- Produces:
  ```cpp
  namespace crow {
  enum class Refresh { None, Partial, Full };
  struct TickState { int64_t lastDrawUtc = 0; int32_t lastFullLocalHour = -1; /* days*24+hour */ };
  // clockValid false: no draw scheduling (caller shows messages itself).
  // button / first draw / new local hour → Full; else a new minute since lastDrawUtc → Partial.
  Refresh refreshAt(TickState &, int64_t nowUtc, int32_t localDayHour, bool clockValid, bool button);
  // Milliseconds until the next whole minute (+200 ms margin), 1000…60200.
  uint32_t msToNextMinute(int64_t nowUtcMs);
  }
  ```
- [ ] **Step 1: Failing tests:** `test_first_draw_full`; `test_partial_each_minute` (12:01, 12:02 → Partial); `test_full_refresh_once_per_hour` (12:59 Partial, 13:00 Full, 13:01 Partial); `test_button_full`; `test_clock_jump_back` (DST 03:00→02:00: 02:00 local hour already had a Full → Partial, never two Fulls in one minute); `test_tick_without_clock` (None); `test_tick_wifi_down_still_redraws` (refreshAt doesn't take WiFi state: Partial each minute regardless; documents that WiFi is not an input); `test_ms_to_next_minute` (at :59.9 → 300 ms, at :00.0 → 60200).
- [ ] **Step 2:** Run (`pio test -e native` in `crowpanel-dashboard`, or g++ + Unity), expect fail.
- [ ] **Step 3:** Implement.
- [ ] **Step 4:** Pass.
- [ ] **Step 5:** Commit `crowpanel-dashboard: minute tick logic`.

### Task 8: Firmware

**Files:**
- Create: `crowpanel-dashboard/src/main.cpp`, `src/config.h` (copy of LilyGo's minus `REFRESH_MINUTES`/battery, plus `MENU_BUTTON 2`), `src/secrets.example.h` (same keys as LilyGo), `.gitignore` (`src/secrets.h`, `.pio`)

**Interfaces:**
- Consumes: `home::Fetcher`, `home::dueAt`/`mark*` (Tasks 2–3), `crow::renderHome/renderMessage` (Task 6), `crow::refreshAt/msToNextMinute` (Task 7).

- [ ] **Step 1:** `setup()`: Serial, TZ, IO7 HIGH, SPI + GxEPD2 init as Task 0, MENU as `INPUT_PULLUP`, `SET_LOOP_TASK_STACK_SIZE(16 * 1024)`. `SavedState` in RAM, `resetSavedState`. Show `Verbinden...` (full). WiFi connect (timeout `WIFI_TIMEOUT_MS`), NTP; on failure `Geen verbinding` + `WiFi "<ssid>" niet bereikbaar`, keep retrying every minute.
- [ ] **Step 2:** `loop()`: sleep `msToNextMinute`, (light `delay`, not deep sleep), or wake early on MENU (poll every 50 ms). Reconnect WiFi if down (non-blocking, max 10 s). `dueAt` → run due fetches → `mark*`. `refreshAt` → Full: `display.setFullWindow()` + `display.display(false)`; Partial: `display.setFullWindow()` + `display.display(true)`. Draw via `renderHome(display, d)`. Log one line per tick: `[tick] HH:MM partial|full, wan ok|fail, fetched: prices weather waste`.
- [ ] **Step 3:** Board compile of env `crowpanel` on Rudy's Mac (Remote Control). Expected: success.
- [ ] **Step 4:** Commit `crowpanel-dashboard: firmware`.

### Task 9: Docs and hardware check

**Files:**
- Create: `crowpanel-dashboard/README.md` (what's shown, preview images, MENU = refresh now, USB only / battery not supported, secrets setup, UniFi key as LilyGo README, build/flash/test commands)
- Modify: root `README.md` (list the new experiment and `shared/`)

- [ ] **Step 1:** Write the docs.
- [ ] **Step 2:** Rudy flashes the CrowPanel: checks minute updates without flash, full refresh on the hour, MENU refreshes, badge appears within a minute when KPN is unplugged (evening only).
- [ ] **Step 3:** Rudy flashes the LilyGo once and checks one wake cycle (Task 3 move).
- [ ] **Step 4:** Commit `crowpanel-dashboard: README`; open the PR.
