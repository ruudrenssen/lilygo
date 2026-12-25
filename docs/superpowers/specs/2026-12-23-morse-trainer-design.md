# Morse trainer: design

A small standalone gadget that teaches Rudy Morse code, both hearing it and
sending it. It runs on the LilyGo 4.7" e-paper board without a case
(Screen-4.7-S3 V2.4) and replaces the home dashboard there.

**[Rudy]** marks what Rudy decided. Everything else is a proposal.

## What it's for

- Learn to recognise letters by ear and to tap them yourself. **[Rudy]**
- Two ways of learning, with a menu to switch between them. **[Rudy]**
- Use the buzzer and button Rudy already has. **[Rudy]**
- Start from zero: no Morse knowledge needed.
- The screen text is in English. **[Rudy]**

It would be a failure if it only taught reading dots and dashes off the screen,
or if starting a session took more than a few taps.

**Not in this version:** WiFi, LoRa, sending messages, sound through a phone,
punctuation, listening to whole words.

## Using it

### Start screen

```
┌──────────────────────────────────────────────┐
│ Morse trainer                        [85%]   │
│                                              │
│  [■ By sound     ]   [  Easy first   ]       │
│                                              │
│  Your letters:  K  M  U          3 of 36     │
│                                              │
│  [    LISTEN    ]    [     SEND     ]        │
│                                              │
│                              [ Settings ]    │
└──────────────────────────────────────────────┘
```

Tap a method to switch. Each method keeps its own letters and progress, and the
trainer remembers which one you used last.

### The two methods

| | By sound | Easy first |
| --- | --- | --- |
| Starts with | K and M | E and T |
| Speed of the letters | 20 words a minute from the start | 5 words a minute, 1 faster after every 2 new letters, up to 20 |
| Speed for your own tapping | 10 words a minute | same as the letters, up to 10 |
| Words | no | short words when Send can make them from your letters, such as TEA |

Order, letters and digits, 36 in total:

- By sound: K M U R E S N A P T L W I J Z F O Y V G 5 Q 9 2 H 3 8 B 4 7 C 1 D 6 0 X
- Easy first: E T I A N M S U R W D K G O H V F L P J B X C Y Z Q 1 2 3 4 5 6 7 8 9 0

### Listen

The buzzer plays a letter. You tap what you heard on a keyboard at the bottom of
the screen. Letters you don't have yet, and buttons that do nothing right now, are
gray and don't react. **[Rudy]**

- Right: the next letter plays after a short pause.
- Wrong: the screen shows the right letter with its dots and dashes, and plays it again.
- **Play again** repeats the sound as often as you like.

### Send

The screen shows a letter and you tap it on the button, hearing your own beeps.
After a short silence the trainer shows what it understood. If that was wrong,
it plays the letter the way it should sound and you try once more; the first try
counts. Words go letter by letter, with the current letter marked.

A small dash under the letter works as a metronome: it jumps left and right, once per
beat. **[Rudy]** A beat is as long as a dot, so a dash is three beats.

The whole screen except Stop works like the button, so Send can also be used
without it. **[Rudy]**

### Sessions and new letters

- A session is 20 questions, about 5 minutes. You can stop at any time.
- With 18 or more of 20 right in **Listen**, the next letter is added. It is
  introduced on its own screen, with its sound, before it's asked.
- **Send** shows your score but doesn't hold you back.
- New letters and letters you often get wrong come up more often.

### Settings

Pitch (400 to 1000 Hz, starts at 600) with a test beep, "add a letter now", and
"start over" for the current method, which asks for confirmation.

### Switching off

After 5 minutes without a tap it saves and goes to sleep. The button SENSOP_VN
on the board wakes it. The screen shows a moon, "Sleeping" and "Press SENSOP_VN to
wake me up", without buttons (Rudy, 25 Dec: the start screen looked like it still
worked). Progress survives sleep and an empty battery.

## The hardware

Each part gets its own white socket. A Grove cable must not go straight in: the
wire order differs. Rudy moved the wires in the plugs on the board's end, no soldering.

| Part's wire | Buzzer goes to | Button goes to |
| --- | --- | --- |
| yellow (message) | IO48, socket P4 pin 2 | IO16, socket P5 pin 3 |
| red (power) | 3V3, P4 pin 1 | 3V3, P5 pin 1 |
| black (return) | GND, P4 pin 4 | GND, P5 pin 4 |
| white | not connected | not connected |

- Pins are from LilyGo's V2.4 schematic. P4 is the socket next to the SD card slot;
  pin 1 is the end nearest that slot. Both parts work this way on Rudy's board.
- The button must not go on IO45: that pin is read while the board starts, and a
  pressed button could stop it from starting.
- IO16 is shared with the SD card slot, so the slot stays empty. Not IO15 next to it: the
  board has a 10k resistor to 3.3 V there, which reads as a button that is always pressed.
- The sockets only have power while the board's 3.3 V switch for the screen is on.

### First step: a parts test

Before the trainer itself, a tiny test program beeps at several pitches and shows
whether the button is pressed. It answers what paper can't:

1. Can the buzzer play a comfortable pitch, or only its own? If only its own, the
   pitch setting goes away and the rest stays the same.
2. Do the sockets keep power between screen updates with the screen's high voltage
   off? **No** (tested 23 Dec): after `epd_poweroff_all()` the buzzer was much fainter.
   One switch feeds both, so the panel power stays on until the trainer sleeps.

## Approaches

**How to teach.** Only By sound (Koch method), only Easy first, or both. Rudy chose
both with a menu. It costs little extra: they are the same screens with a different
letter order and speed.

**How to connect.** On the cased T5 Pro only the shared I2C socket is reachable, so
it needed a new buzzer. This board has two free sockets. Rudy chose this board.

**How to build.** A new `morse-trainer/` folder with its own PlatformIO project, like
the other experiments, using the same screen and touch libraries (chosen). Building
it into the home dashboard would mix two unrelated programs.

## For the builder

- Pure logic in a library without hardware calls, tested on the computer: Morse table,
  timing, decoder, letter picking, session and progress.
- Timing: one unit is 1200 / wpm ms; dash 3 units, gap within a letter 1 unit. When
  decoding, a press under 2 units is a dot, and 700 ms of silence ends the letter
  (or 5 units, if longer).
- Beeps and button timing run from a timer, never from the drawing code, so a screen
  update can't stretch a beep or miss a press. Debounce about 10 ms. The button reads
  high when pressed.
- Don't redraw while a letter is playing or being tapped. Only the
  pixels that change are refreshed, without a flash. **[Rudy]** The full screen is only
  cleared after waking up and before sleeping, which also removes ghosting.
- Picking letters: weight 3 for the newest letter, plus 1 for each miss in its last
  10 answers, 1 otherwise; never the same letter three times in a row.
- Progress per method in NVS with a version number, saved after every session and
  before sleep. Unreadable data means starting fresh, not crashing.
- Reuse `shared/homemodel/battery` for the battery level. Below 3.3 V twice in a row:
  save, show "Battery empty", sleep.
- Screen text is kept in one file.
- Screen previews rendered on the computer, like the home dashboard's, for Rudy to
  approve before flashing.

## Done when

- Rudy can do a Listen and a Send session in both methods on the real board.
- Progress is still there after unplugging the battery.
- A letter tapped cleanly at 10 words a minute is recognised.
