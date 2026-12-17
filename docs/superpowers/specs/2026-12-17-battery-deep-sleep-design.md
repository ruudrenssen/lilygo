# Home dashboard on battery: deep sleep and battery icon

Date: 2026-12-17 · Board: LilyGo T5 4.7" V2.3 ESP32-S3 · Applies to `home-dashboard/`

## Intent

Rudy bought a 3.7 V 2000 mAh LiPo for the board. The home dashboard will hang
**mostly without a cable** and be charged now and then over USB. Today it keeps
WiFi on all the time and would last only about 15 to 20 hours on that battery.
This change makes it last weeks and shows the battery state on screen, so Rudy
knows when to charge it.

## Goals

- Deep sleep between updates; wake every 15 minutes (`REFRESH_MINUTES`), fetch
  what's due, redraw the whole screen, sleep again. Target: about 3 to 4 weeks
  on 2000 mAh (estimate, to be checked on hardware).
- Same behaviour on battery and on USB (the board can't tell which, see Constraints).
- Battery icon in the top-right corner with these states:
  - **level**: outline filled to the charge level;
  - **charging**: level plus a lightning bolt;
  - **full**: full outline, no bolt (charged and steady on USB);
  - **last 3%**: empty outline with an exclamation mark;
  - **empty**: see "Running out" below.
- Keep showing the last good data when a source fails, as today.
- The button labelled SENSOP_VN (IO21; the other two are REST and STR_100) wakes the board early and refetches everything
  ("refresh now").

## Non-goals

- **Stopping the charge at 80%.** Not possible in firmware (see Constraints).
  Rudy agreed on 2026-12-17 to drop it. A smart plug or a hardware switch could
  add it later.
- Measuring real power draw. The runtime numbers are estimates; Rudy checks on
  hardware.
- Battery support for `truenas-dashboard/`.

## Anti-goals

- An icon that claims "charging" or "full" with confidence it doesn't have and
  flips back and forth between wakes.
- Draining the LiPo to zero: below the empty threshold the board stops waking.
- Writing flash on every wake.
- Anything that weakens the secrets rules: firmware never logs keys or passwords.

## Constraints (from the V2.3 schematic, `LilyGo-EPD47/schematic/T5-ePaper-S3-V2.3.pdf`)

- Charger U9 is an HX6610S linear charger. It charges whenever USB power is
  present, always to 4.2 V. Its CHRG and STDBY outputs only drive LED1/LED2;
  neither reaches a GPIO. It has no enable pin the ESP32 can reach.
- There is no USB-present (VBUS) signal on a GPIO. A power switch (Q3, SI2301)
  disconnects the battery from the load when USB is in, so on USB the measured
  battery voltage is the charger's output.
- Battery voltage: `BAT_ADC` on GPIO14 (`BATT_PIN`), 100k/100k divider, so ×2.
  The divider is only powered while the panel is on (`epd_poweron()`), as found
  in `truenas-dashboard/src/main.cpp` `readBatteryVolts()`. With no battery it
  reads about 0.
- Deep sleep wipes RAM and PSRAM. Only RTC memory (8 KB) survives.
  `Agenda` (320 events, ~12 KB) does not fit as is.
- Only RTC GPIOs (0–21) can wake deep sleep. The SENSOP_VN button (IO21) can; the touch
  interrupt (IO47) can't, so a tap no longer refreshes.
- On wake the board boots from `setup()`; WiFi connect + NTP happen every wake.

## Approaches

1. **Deep sleep, last good data in RTC memory (chosen by Rudy, 2026-12-17).**
   Longest battery life. Tap-to-refresh goes away; the button stays. The main
   loop becomes a single "wake, work, sleep" pass.
2. Light sleep with WiFi off. RAM kept, code mostly unchanged, tap still works.
   PSRAM retention keeps drawing power: guessed 2 to 3 weeks.
3. Deep sleep with data saved to flash. Fits everything but writes flash 96
   times a day for no gain over 1. Dropped.

## Design

### Wake cycle

1. Boot (timer, button, or power-on). Read the wake cause.
2. Power the panel rail briefly and read the battery voltage (average a few
   samples). Decide the battery state (below).
3. If **empty**: draw the empty screen and sleep with only the button as wake
   source (no timer). Stop here.
4. Connect WiFi, sync time via NTP. Give up after a time limit (builder's call,
   about 20 s) and go on with the saved data.
5. Fetch what's due, same schedule as today:
   - prices (dynamisch-tarief, EnergyZero fallback): every wake;
   - WAN status: every wake (an outage now shows up within 15 minutes);
   - weather: hourly;
   - waste calendar: once a day after 0:00 (and retried at later wakes until it
     succeeds), and on button/power-on.
   Button wake or power-on: fetch everything.
6. Redraw the whole screen, including the battery icon.
7. Save the state to RTC memory, turn WiFi off, sleep until one minute past the
   next quarter (as `nextQuarter()` does today), with the button as second wake
   source.

### What survives sleep (RTC memory)

A versioned struct (magic + version so a new firmware or a cold boot starts
clean), roughly:

- agenda trimmed to what the screen can show: upcoming events, a few dozen (builder
  picks the count, must cover the 5 agenda rows plus a margin until the next
  successful daily fetch);
- `PriceSeries` (64 points), learned `PriceCosts`;
- `Weather`, `WanStatus`, `Freshness`, the next-fetch times, and the
  "waste due" flag;
- the last two or three battery voltages and the last shown battery state.

Fits well inside 8 KB. The full `Agenda` is still parsed into PSRAM during a
waste fetch and then trimmed into RTC memory.

### Battery state from voltage

- **Level**: voltage → % from a LiPo discharge table (builder's call, e.g.
  4.20 V = 100%, 3.30 V = 0%), only meaningful on battery. Accuracy about ±5%.
- **Charging**: voltage rose by more than a threshold since the previous wake
  (builder picks it; must beat ADC noise), or is above what a resting cell can
  show. Shown as the level plus a bolt.
- **Full**: at or near 4.2 V and not falling over the last two wakes. Right
  after unplugging it may show "full" for a wake or two; acceptable.
- **Last 3%**: level ≤ 3% → empty outline with "!".
- **Empty**: below the cut-off voltage (builder's call, around 3.3 V under
  load). The board draws a plain message ("Batterij leeg" / "Laad de batterij
  op") so it is obvious that the data is stale, then sleeps with the button as
  the only wake source. Plugging in USB doesn't wake it; Rudy presses the button
  (or reset) after charging.
- **No battery** (reads about 0 V): no icon.

Smoothing (builder's call): avoid flipping between charging and full or level
on one noisy reading.

### The icon

Top-right corner, clear of the weather icon and of the WAN badge (badge
starts at x = 346 and grows right; the icon sits right of it at the far
corner). About 48 × 24 px, black outline, black fill for the level, drawn with
the existing framebuffer helpers in `ui.cpp`, added to `ScreenData`.

```
level 60%     charging      full          last 3%
┌──────┐      ┌──────┐      ┌──────┐      ┌──────┐
│████  │▌     │██ ⚡  │▌     │██████│▌     │  !   │▌
└──────┘      └──────┘      └──────┘      └──────┘
```

The exact look is checked on the desktop preview (`tools/preview`) with one
PNG per state before flashing.

### Other changes that follow

- Touch is no longer used for refresh; `setupTouch()` and touch polling go.
  The README says the button refreshes.
- Serial output still works during a wake. Flashing while it sleeps needs the
  BOOT button held at plug-in, or a press of the side button right before
  upload; the README says so.
- The startup "Verbinden..." screen only shows on power-on, not on every wake
  (it would cost a second full refresh every 15 minutes).

### Calls made while writing this up (Claude's, Rudy can overrule)

- **"Router onbereikbaar"** still needs two failed polls in a row, so one
  hiccup doesn't raise it. The failure counter is kept in RTC memory. With one
  poll per wake this can take up to 30 minutes to show.
- **Power-on with no WiFi and no saved data**: show the existing "Geen
  verbinding" message, sleep a fixed 15 minutes, button still wakes it.
- **Touch controller**: initialised once and put into its own sleep mode before
  each deep sleep, so it doesn't eat the battery. Checked on hardware.

## Testing

- Host tests (Unity, `test/test_model`): voltage → %, battery state decisions
  from voltage histories (charging, full, level, last 3%, empty, no battery,
  noisy readings), agenda trimming, and the RTC state struct round trip.
- Preview PNGs for each icon state.
- Compile check for the board as in earlier work.
- On hardware (Rudy): flash, watch a few wake cycles on serial, unplug and
  plug USB, and measure runtime.

## Left to the builder

The exact thresholds and discharge table, the WiFi time limit, the trimmed agenda
size, icon pixel layout within the stated look, where the battery code lives
(model library for the pure logic, `main.cpp` for the ADC and sleep).
