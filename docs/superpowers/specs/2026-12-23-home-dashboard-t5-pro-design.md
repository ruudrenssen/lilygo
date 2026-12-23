# Home dashboard on the T5 E-Paper S3 Pro

**Why:** Rudy wants the home dashboard on the new cased board too. The existing
firmware can't run there: screen, touch, battery and sleep are wired differently.

**Goal:** the same picture and the same 15-minute schedule on the Pro, with its
own flash command. **Non-goals:** layout changes, front light, touch, LoRa, GPS.
The V2.3 build must keep behaving as it does now.

## Approaches

1. **One project, one build per board (chosen).** `src/board.h` names the few
   things that differ; `board_t5_v23.cpp` and `board_t5_pro.cpp` implement them.
   Layout, fetching and sleep logic stay shared.
2. A separate project folder, like the CrowPanel. Fits a different layout, but
   here it would copy the whole layout for nothing.
3. epdiy (used by LilyGo's factory firmware) to drive the panel. Its function
   names clash with LilyGo-EPD47, which draws the picture.

FastEPD drives the panel instead, set up the way LilyGo's own FastEPD examples
for this board do it.

## Decisions

- Refresh button: BOOT (IO0). The other button sits behind the port expander and
  can't wake the board.
- Battery voltage from the BQ27220, charging and full from the BQ25896 (1 A, watchdog off).
- LoRa/GPS power off, front light off, touch chip asleep and held in reset.
- The expander pin of the other button goes back to input after panel setup:
  FastEPD drives it low, which would cost 0.3 mA in deep sleep.

## Only the real board can tell

Picture quality and orientation, whether BOOT wakes it, battery values, and runtime.
