# Morse trainer

Teaches Morse code on the LilyGo 4.7" e-paper board without a case
(Screen-4.7-S3 V2.4), with a Grove buzzer and a Grove button: hear a letter and
pick it on the screen, or see a letter and tap it yourself.

![Screens](docs/screens.png)

- **By sound** starts with K and M, at 20 words a minute from the first day.
- **Easy first** starts with E and T, slowly, and gets faster as you learn more
  letters. Send also has short words here.
- **Listen:** 20 letters. With 18 or more right you get a new one.
- **Send:** 20 letters or words, tapped on the button or anywhere on the
  screen except Stop, so it also works without the button. A small dash jumps
  left and right like a metronome: a dot is one beat, a dash is three. Shows your score, never holds you back.
- Each method keeps its own progress, also without power.
- After 5 minutes without a tap it goes to sleep and shows a moon and "Sleeping".
  Touch doesn't work then. SENSOP_VN wakes it.

## Wiring

**Unplug USB and the battery first, and check every wire before connecting them again.**

| Part's wire | Buzzer | Button |
| --- | --- | --- |
| yellow | IO48 (socket P4, pin 2) | IO16 (socket P5, pin 3) |
| red | 3V3 (P4, pin 1) | 3V3 (P5, pin 1) |
| black | GND (P4, pin 4) | GND (P5, pin 4) |
| white | not connected | not connected |

- **Don't plug a Grove cable straight into the board:** its wires are in another
  order than the board's sockets.
- So move the wires in the plug on the board's end. Seen from the back, with the SD
  card slot to the right of the two sockets, from left to right:
  - button, left socket (P5): black, yellow, white, red
  - buzzer, right socket next to the SD card slot (P4): black, white, yellow, red
- Never connect the button to IO45. Keep the SD card slot empty: it shares IO16. IO15 (P5, pin 2) can't be used: the board pulls it high,
  which looks like a pressed button.

## Test the parts, then flash

```sh
cd morse-trainer
pio run -e parts-test -t upload && pio device monitor   # follow the screen
pio run -e t5-s3 -t upload                              # the trainer
```

The parts test beeps at five pitches and then checks the button.

The sockets only have power while the panel does, so the trainer keeps the panel's
power on until it goes to sleep. That uses more battery while it's awake.

If the board doesn't show up as a USB port: hold STR_100, press REST, release STR_100.

## For developers

```sh
pio test -e native       # lessons, key timing, tap targets, on your computer
tools/preview/build.sh   # draws every screen to tools/preview/out/ (after one `pio run`)
```

`lib/morse` decides everything and knows no hardware; `src/` connects it to the
panel, touch, buzzer and button. All screen text is in `src/screen_text.h`, pins
and times in `src/config.h`. `tools/fonts/make-fonts.sh` regenerates the fonts
(Roboto, Apache 2.0). [Design](../docs/superpowers/specs/2026-12-23-morse-trainer-design.md).
