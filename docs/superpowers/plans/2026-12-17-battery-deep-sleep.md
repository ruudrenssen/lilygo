# Home dashboard on battery: deep sleep and battery icon — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The home dashboard sleeps between 15-minute updates, keeps its last good data across sleep, and shows a battery icon in the top-right corner.

**Architecture:** Pure logic (battery state from voltages, what survives sleep, wake times) goes into the host-tested `lib/homemodel` library as two new focused files. `ui.cpp` draws the icon and the empty screen. `main.cpp` changes from a forever-loop into one pass per wake: read battery, connect, fetch what's due, redraw, save, deep sleep.

**Tech Stack:** Arduino-ESP32 2.0.x via PlatformIO (`espressif32@6.12.0`), LilyGo-EPD47 (pinned esp32s3 commit), SensorLib 0.3.1 (GT911), ArduinoJson 7, Unity for host tests.

**Spec:** `docs/superpowers/specs/2026-12-17-battery-deep-sleep-design.md`

## Global Constraints

- Board: LilyGo T5 4.7" V2.3 ESP32-S3. Battery ADC on `BATT_PIN` (GPIO14), 100k/100k divider: volts = `analogReadMilliVolts(BATT_PIN) * 2 / 1000`, only valid between `epd_poweron()` and `epd_poweroff()`.
- Wake button: IO21 (`BUTTON_1`), printed **SENSOP_VN** on the board; active low. The other buttons are REST (reset) and STR_100 (boot). Use the name SENSOP_VN in all user-facing text.
- Wake every `REFRESH_MINUTES` (15), at one minute past the quarter, as `nextQuarter()` does today.
- No 80% charge limit (dropped by Rudy). Same behaviour on USB and battery.
- On-screen text is Dutch. Empty screen: title `Batterij leeg`, detail `Laad op en druk op SENSOP_VN`.
- Never log the WiFi password or the UniFi API key.
- No flash writes per wake: saved state lives in RTC memory only.
- RTC memory is 8 KB; `SavedState` must stay ≤ 6 KB (`static_assert`).

## Review Focus

1. **Cold boot with garbage RTC memory.** `RTC_NOINIT_ATTR` memory holds random bytes after power-on; a global with default member initialisers placed in `RTC_DATA_ATTR` is re-constructed (wiped) on every boot. Expected: power-on starts clean, a wake restores. Pinned by `test_saved_state_rejects_garbage` and `test_saved_state_round_trip` (Task 2), and by storing the state as raw bytes (Task 4).
2. **One noisy ADC reading.** Expected: the icon doesn't flip between charging, full and level on a ±10 mV wobble. Pinned by `test_battery_noise_does_not_flip` (Task 1).
3. **No battery fitted, running on USB.** ADC reads about 0 V. Expected: no icon, and never the empty screen. Pinned by `test_battery_none` (Task 1).
4. **Clock not set (first power-on, WiFi down).** Expected: "Geen verbinding" message, sleep a fixed 15 minutes, button still wakes. Pinned by `test_sleep_seconds_without_clock` (Task 2).
5. **Midnight between two wakes / agenda trimmed to stale days.** Expected: past days drop off and the trimmed agenda still fills the 5 rows. Pinned by `test_trim_agenda_skips_past_days` and `test_trim_agenda_caps_count` (Task 2).

---

### Task 1: Battery state from voltage

**Files:**
- Create: `home-dashboard/lib/homemodel/battery.h`, `home-dashboard/lib/homemodel/battery.cpp`
- Test: `home-dashboard/test/test_battery/test_battery.cpp`

**Interfaces:**
- Produces (namespace `home`):
  - `int batteryPercent(float volts);` 0–100, linear interpolation in the table below, clamped.
  - `struct BatteryHistory { float volts[3]; uint8_t count; };` newest at `volts[0]`. Plain aggregate, no default member initialisers (it lives in RTC memory).
  - `void pushReading(BatteryHistory &, float volts);`
  - `enum class BatteryState : uint8_t { None, Level, Charging, Full, Low, Empty };`
  - `struct BatteryView { BatteryState state; int percent; };`
  - `BatteryView batteryView(const BatteryHistory &, BatteryState previous);`
  - Constants: `kNoBatteryVolts = 1.0f`, `kEmptyVolts = 3.30f`, `kFullVolts = 4.15f`, `kRiseVolts = 0.015f`, `kSteadyVolts = 0.010f`, `kLowPercent = 3`.

Discharge table (volts → %): 4.20→100, 4.15→95, 4.11→90, 4.08→85, 4.02→80, 3.98→75, 3.95→70, 3.91→65, 3.87→60, 3.85→55, 3.84→50, 3.82→45, 3.80→40, 3.79→35, 3.77→30, 3.75→25, 3.73→20, 3.71→15, 3.69→10, 3.61→5, 3.30→0.

Decision order in `batteryView` (v0 = newest, v1 = previous, if any):
1. `v0 < kNoBatteryVolts` → None.
2. `v0 < kEmptyVolts` → Empty.
3. `count ≥ 2`, `v0 ≥ kFullVolts`, `v0 ≥ v1 - kSteadyVolts` → Full.
4. `count ≥ 2` and `v0 - v1 ≥ kRiseVolts` → Charging; or `previous == Charging` and `v0 ≥ v1 - kSteadyVolts` → stays Charging.
5. `batteryPercent(v0) ≤ kLowPercent` → Low.
6. otherwise Level. `percent` is always `batteryPercent(v0)` (100 for Full).

- [ ] **Step 1: Write the failing tests** in `test/test_battery/test_battery.cpp` (same Unity layout as `test/test_model/test_model.cpp`):
  - `test_percent_table`: `batteryPercent(4.20f)==100`, `(4.25f)==100`, `(3.84f)==50`, `(3.30f)==0`, `(3.00f)==0`, `(3.65f)` is 7 or 8.
  - `test_battery_none`: history `{0.05}` → None.
  - `test_battery_empty`: `{3.25}` → Empty.
  - `test_battery_low`: `{3.45, 3.46}` previous Level → Low, percent ≤ 3.
  - `test_battery_level`: `{3.84, 3.86}` previous Level → Level, percent 50.
  - `test_battery_charging`: `{3.90, 3.87}` → Charging; then `{3.905, 3.90}` previous Charging → still Charging.
  - `test_battery_full`: `{4.19, 4.20}` → Full, percent 100; single reading `{4.19}` → Level (not Full yet).
  - `test_battery_unplugged_after_charging`: `{3.95, 4.00}` previous Charging → Level.
  - `test_battery_noise_does_not_flip`: `{3.851, 3.86}` previous Level → Level; `{3.86, 3.851}` previous Level → Level (rise of 9 mV is below `kRiseVolts`).
  - `test_push_reading`: pushing 4 readings keeps 3, newest first.
- [ ] **Step 2: Run, expect a compile failure** (`battery.h` missing).
  Run on Rudy's Mac: `~/.platformio/penv/bin/pio test -e native -f test_battery`. In the cloud container (PlatformIO registry blocked): `g++ -std=gnu++17 -I lib/homemodel -I $UNITY/src -I $AJSON/src test/test_battery/test_battery.cpp lib/homemodel/*.cpp $UNITY/src/unity.c -o /tmp/tb && /tmp/tb`, with Unity and ArduinoJson 7 downloaded from their GitHub releases.
- [ ] **Step 3: Implement** `battery.h` / `battery.cpp` with the interfaces, table and order above.
- [ ] **Step 4: Run test_battery and test_model, expect all PASS.**
- [ ] **Step 5: Commit** `home-dashboard: battery state from voltage`.

### Task 2: What survives deep sleep

**Files:**
- Create: `home-dashboard/lib/homemodel/sleep_state.h`, `home-dashboard/lib/homemodel/sleep_state.cpp`
- Test: `home-dashboard/test/test_sleep/test_sleep.cpp`

**Interfaces:**
- Consumes: `BatteryHistory`, `BatteryState` (Task 1); `Event`, `Agenda`, `PriceSeries`, `PriceCosts`, `Weather`, `WanStatus`, `Freshness`, `Ymd`, `daysFromCivil` from `home_model.h`.
- Produces (namespace `home`):
  - `constexpr size_t kSavedEvents = 40;`
  - `struct SavedState` with: `uint32_t magic, version, checksum; Event events[kSavedEvents]; uint16_t eventCount; PriceSeries prices; PriceCosts costs; Weather weather; WanStatus wan; uint8_t wanFailures; Freshness fresh; int64_t nextWasteUtc, nextWeatherUtc; bool wasteDue; BatteryHistory battery; BatteryState shownBattery;`
  - `constexpr uint32_t kSavedMagic = 0x48444231; /* "HDB1" */` and `kSavedVersion = 1` (bump when the struct changes).
  - `void resetSavedState(SavedState &);` fresh defaults (default-constructed members, `wasteDue = true`, next times 0, counts 0), then seals.
  - `void sealSavedState(SavedState &);` sets magic, version and checksum.
  - `bool savedStateValid(const SavedState &);` magic, version and checksum match.
  - `size_t trimAgenda(const Agenda &, Ymd today, Event *out, size_t max);` copies events with `day >= today`, in order, at most `max`.
  - `void restoreAgenda(const SavedState &, Agenda &);`
  - `int64_t sleepSeconds(int64_t nowUtc, bool clockValid, int refreshMinutes);` seconds until one minute past the next refresh boundary (same rule as `nextQuarter()` in `main.cpp`), at least 60; `refreshMinutes * 60` when the clock isn't valid.
  - `static_assert(sizeof(SavedState) <= 6 * 1024)`.

Checksum: any simple 32-bit hash (e.g. FNV-1a) over the bytes after the `checksum` field.

- [ ] **Step 1: Write the failing tests:**
  - `test_saved_state_round_trip`: reset, fill 3 events, one price, `wanFailures = 1`, seal; `memcpy` into a byte buffer and back → `savedStateValid` true, fields equal.
  - `test_saved_state_rejects_garbage`: a buffer of `0xA5` bytes → false; a valid state with one byte flipped in `prices` → false; valid state with `version = 0` → false.
  - `test_trim_agenda_skips_past_days`: agenda with 15, 16, 17, 18 Dec; today 17 Dec → 2 events, first is 17 Dec.
  - `test_trim_agenda_caps_count`: 100 future events → returns `kSavedEvents`.
  - `test_sleep_seconds`: now = 10:01:00 UTC → 900 (wake 10:16:00); 10:14:59 → 61; 10:00:30 → 60 (raw 30 s to 10:01:00, clamped to the 60 s minimum).
  - `test_sleep_seconds_without_clock`: `sleepSeconds(0, false, 15) == 900`.
- [ ] **Step 2: Run** (`pio test -e native -f test_sleep`, or the g++ command from Task 1 with this file), **expect compile failure.**
- [ ] **Step 3: Implement** `sleep_state.h` / `.cpp`. Move `nextQuarter()`'s rule here so `main.cpp` uses `sleepSeconds()` instead.
- [ ] **Step 4: Run all three native test suites, expect PASS.**
- [ ] **Step 5: Commit** `home-dashboard: state that survives deep sleep`.

### Task 3: Battery icon and empty screen

**Files:**
- Modify: `home-dashboard/src/ui.h`, `home-dashboard/src/ui.cpp`, `home-dashboard/tools/preview/preview.cpp`

**Interfaces:**
- Consumes: `BatteryView`, `BatteryState` (Task 1).
- Produces: `ui::ScreenData::battery` (`home::BatteryView`, default `{BatteryState::None, 0}`); `drawBattery()` called from `renderHome()` before `drawBadge()`. The empty screen reuses `ui::renderMessage(fb, "Batterij leeg", "Laad op en druk op SENSOP_VN")`.

Look (spec, "The icon"): top-right corner, about 48 × 24 px plus a 4 × 10 px terminal on the right, 3 px black outline, right edge at x ≈ 944, top at y ≈ 16 (same top as the WAN badge, `kBadgeY`). Level: black fill from the left, width proportional to percent (at least 2 px when > 3%). Charging: level fill plus a lightning bolt in the middle drawn in the opposite colour of what's under it (white on black fill, black on white). Full: fully filled, no bolt. Low: empty outline with a 4 px wide "!" centred. None: draw nothing. Empty is never drawn by `renderHome` (main shows the message instead). Make sure the icon clears the weather icon (`kWeatherCx = 722`, `kWeatherCy = 136`) and that a long WAN badge (starts at `kRightX = 346`) doesn't overlap it; if it would, stop the badge 16 px left of the icon.

- [ ] **Step 1: Add preview cases** in `tools/preview/preview.cpp`: `battery-level-60`, `battery-charging-40`, `battery-full`, `battery-low`, plus the existing `odido-offline` case with `battery-level-60` set, and `battery-empty` via `renderMessage`.
- [ ] **Step 2: Implement** `ScreenData::battery` and `drawBattery()` with the look above.
- [ ] **Step 3: Build and run the preview** (`tools/preview/build.sh`), expect the six new PNGs. Open each and check: icon in the corner, no overlap with the weather icon or the badge, bolt visible on both fill and empty part.
- [ ] **Step 4: Copy the PNGs to `/mnt/project-files/home-dashboard/`** (named `preview-battery-*.png`) for Rudy.
- [ ] **Step 5: Commit** `home-dashboard: battery icon`.

### Task 4: Wake cycle in main.cpp

**Files:**
- Modify: `home-dashboard/src/main.cpp`, `home-dashboard/src/config.h`, `home-dashboard/README.md`

**Interfaces:**
- Consumes: everything from Tasks 1–3.

Shape of the new `setup()` (one pass; `loop()` is never reached):
1. `Serial.begin`, allocate framebuffer, `epd_init()`.
2. Restore: `RTC_NOINIT_ATTR` aligned byte buffer of `sizeof(SavedState)`; `memcpy` into a `SavedState` in RAM (static, not on the 16 KB loop stack). If `esp_reset_reason()` is `ESP_RST_POWERON` or `!savedStateValid` → `resetSavedState`. Restore agenda into PSRAM with `restoreAgenda`.
3. Wake cause: `esp_sleep_get_wakeup_cause()`. `ESP_SLEEP_WAKEUP_EXT0` (button) or a cold boot → "refresh all" (waste due now, weather due now).
4. Battery: `epd_poweron()`, average 8 × `analogReadMilliVolts(BATT_PIN)`, `epd_poweroff()`, `pushReading`, `batteryView(history, shownBattery)`. If Empty → `renderMessage` empty screen, push, save, `sleepForever()` (ext0 on IO21 only, no timer). Log the voltage and state on serial.
5. Cold boot only: show "Verbinden..." as today.
6. WiFi + NTP with a 20 s limit (`WIFI_TIMEOUT_MS` in `config.h`). On timeout: if there's saved data and the clock is valid, redraw with it; otherwise "Geen verbinding" message. Then sleep.
7. Fetch: WAN every wake (keep the two-failures rule, counter in `SavedState::wanFailures`); prices every wake; weather when `now ≥ nextWeatherUtc`; waste when `wasteDue && now ≥ nextWasteUtc`, or on a new day. After a waste fetch, `trimAgenda` into the saved state.
8. Redraw with `ScreenData::battery` set; `shownBattery` = shown state.
9. Touch: `setupTouch()` once per wake only to send the GT911 to sleep (SensorLib `TouchDrvGT911::sleep()`, check it exists in 0.3.1; if not, write the GT911 sleep command 0x05 to register 0x8040). No touch polling.
10. Save: `sealSavedState`, `memcpy` back to the RTC buffer. `WiFi.disconnect(true); WiFi.mode(WIFI_OFF);` `esp_sleep_enable_ext0_wakeup(GPIO_NUM_21, 0)`, `esp_sleep_enable_timer_wakeup(sleepSeconds(...) * 1000000ULL)`, `esp_deep_sleep_start()`.

Remove: the WAN 2-minute polling, touch polling, `WAN_POLL_SECONDS`, the A/B agenda swap is kept only for the fetch itself.

- [ ] **Step 1: Rewrite `main.cpp`** as above; update the header comment (wake every 15 min, button SENSOP_VN refreshes, touch unused).
- [ ] **Step 2: Update `config.h`** (add `WIFI_TIMEOUT_MS 20000`, drop `WAN_POLL_SECONDS`) and **`README.md`**: runs on battery with deep sleep; SENSOP_VN refreshes and wakes after "Batterij leeg"; to flash while it sleeps, hold STR_100 while plugging in USB (or press SENSOP_VN just before uploading); expected runtime is an estimate.
- [ ] **Step 3: Compile check for the board.** On the Mac: `~/.platformio/penv/bin/pio run -e t5-s3`. In the container: the hand-built arduino-esp32 2.0.17 + xtensa gcc setup (project memory `lilygo-project.md`). Expected: no errors; RTC usage in the map file under 8 KB.
- [ ] **Step 4: Run all native tests again, expect PASS.**
- [ ] **Step 5: Commit** `home-dashboard: deep sleep between updates`, push, open a PR.
- [ ] **Step 6: Hardware check (Rudy):** flash, watch two wake cycles on serial (battery voltage and state logged, sleep seconds), unplug/replug USB and check the icon goes Level → Charging → Full over a few wakes, press SENSOP_VN to refresh.
