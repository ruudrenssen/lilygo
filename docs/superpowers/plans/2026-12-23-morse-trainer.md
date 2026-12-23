# Morse trainer Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Firmware that teaches Morse code by ear and by key on the caseless LilyGo T5 4.7" board, plus a small program to test the buzzer and button first.

**Architecture:** Everything that decides something (Morse table, key timing, lessons, screen flow) is a pure C++ library, tested on the computer. The firmware around it does four things: draw a `View`, run sound and key from a 2 ms timer, read touch, and save. The display compares each new picture with the last one and only touches the pixels that changed.

**Tech Stack:** PlatformIO, Arduino-ESP32 2.0.17 (espressif32 6.12.0), LilyGo-EPD47 (pinned commit), SensorLib 0.3.1, Unity.

**Spec:** `docs/superpowers/specs/2026-12-23-morse-trainer-design.md`

## Global Constraints

- Buzzer signal on IO48, button signal on IO16. Never IO45 (read at start) or IO15 (pulled high on the board). The button reads high when pressed.
- One unit is 1200 / wpm ms; dash 3 units, gap within a letter 1 unit. A press under 2 units is a dot. Silence of 700 ms or 5 units, whichever is longer, ends the letter. Debounce 10 ms.
- By sound: 20 wpm, own tapping 10 wpm. Easy first: 5 wpm, 1 faster per 2 new letters, up to 20; own tapping the same up to 10.
- A session is 20 questions. 18 or more right in Listen adds a letter. Send never holds back or adds.
- Letter weight 1 (newest 3), plus 1 per miss in its last 10 answers. Never the same letter three times in a row.
- Pitch 400 to 1000 Hz, starts at 600. Sleep after 5 minutes idle; SENSOP_VN (IO21) wakes.
- No redraw while a letter plays or is being tapped.
- Screen text is English and lives in `src/screen_text.h`.
- Tests: `pio test -e native`. Without the PlatformIO registry, compile the same files with g++ and Unity.

## Review Focus

1. Saved data that is damaged or from another version: start fresh, no crash (Task 3).
2. A button held down, or more than 5 taps in one letter: counts as "not recognised", no overflow (Task 2).
3. Tapping an answer while the letter still plays, or tapping twice: one answer only (Task 4).
4. All 36 letters learned: a perfect session adds nothing and still ends normally (Task 3).
5. The millisecond clock wrapping around in the middle of a letter: decoded correctly (Task 2).

## Files

| File in `morse-trainer/` | Responsibility |
| --- | --- |
| `platformio.ini`, `boards/T5-ePaper-S3.json` | envs `t5-s3`, `parts-test`, `native` |
| `lib/morse/morse_code.{h,cpp}` | letter table, tone patterns |
| `lib/morse/key_decoder.{h,cpp}` | button samples to dots, dashes, letters |
| `lib/morse/lesson.{h,cpp}` | methods, speeds, progress, picking, words |
| `lib/morse/trainer.{h,cpp}` | which screen, what happens on a tap |
| `lib/morse/changes.{h,cpp}` | changed pixels between two pictures |
| `src/ui.{h,cpp}`, `src/screen_text.h` | drawing and tap targets |
| `src/sound.{h,cpp}` | buzzer and key timer |
| `src/display`, `src/touch`, `src/store`, `src/main.cpp` | panel, touch, NVS, loop |
| `tools/parts-test/main.cpp` | first test on the real parts |
| `tools/preview/`, `tools/fonts/` | previews, fonts |

---

### Task 1: Morse table and parts test

**Interfaces — Produces** (namespace `morse`):
- `const char *codeFor(char letter)`: such as `"-.-"`, `nullptr` if unknown
- `char letterFor(const char *code)`: 0 if unknown
- `struct Pattern { uint16_t ms[9]; uint8_t count; }`: tone, gap, tone, ...
- `int unitMs(int wpm)`, `Pattern patternFor(char letter, int wpm)`

- [x] Write `test/test_morse_code`: K is `-.-`, 0 is `-----`, `codeFor('?')` is null; all 36 codes are unique and round-trip; K at 20 wpm is 180, 60, 60, 60, 180; E at 5 wpm is 240.
- [x] Run it, see it fail, implement, see it pass.
- [x] Write `tools/parts-test/main.cpp`: with the panel's high voltage off and the socket power on, play 400, 600, 800, 1000 and 2300 Hz in turn, then beep at 600 Hz while the button is pressed. Print and show each step. A press must also be noticed 10 seconds after a screen update, which answers the socket power question.
- [x] Compile env `parts-test`. Commit.

### Task 2: Key decoder

**Interfaces — Produces:** `class KeyDecoder { void begin(int wpm); void sample(bool pressed, uint32_t nowMs); bool down() const; bool busy() const; bool take(char *code, size_t len); }`. `take` returns true once per finished letter; a code longer than 7 marks comes out as `"?"`.

- [x] Write `test/test_key_decoder` with 2 ms samples: K at 10 wpm; press of 239 ms is a dot and 241 ms a dash at 10 wpm; a letter ends after 700 ms at 10 wpm and after 1200 ms at 5 wpm; 6 ms bounces are ignored; clock wrap in the middle of a letter; nine dots give `"?"`; a held button gives nothing until released.
- [x] Fail, implement, pass, commit.

### Task 3: Lessons and progress

**Interfaces — Produces:**
- `enum class Method : uint8_t { BySound, EasyFirst }`, `enum class Mode : uint8_t { Listen, Send }`
- `const char *orderOf(Method)`, `int listenWpm(Method, int unlocked)`, `int sendWpm(Method, int unlocked)`
- `struct MethodProgress { uint8_t unlocked, introduced; uint16_t misses[2][36]; }`: one bit per answer, 10 bits kept
- `struct Progress { uint16_t version; uint8_t method; uint16_t pitch; MethodProgress methods[2]; }`
- `Progress freshProgress()`, `bool validProgress(const Progress &)`, `void recordAnswer(MethodProgress &, Mode, int index, bool right)`
- `using Random = uint32_t (*)(uint32_t below)`, `int pickLetter(const MethodProgress &, Mode, int last, int beforeLast, Random)`
- `const char *pickWord(const MethodProgress &, Random)`: null with fewer than 3 possible words

- [x] Write `test/test_lesson`: both orders have the same 36 characters and start with KM and ET; Easy first runs at 5 wpm with 2 letters, 6 with 4, 20 with 32 and 36; Send is capped at 10; weights 1, 3 and +1 per miss; an answer older than 10 is forgotten; never three in a row over 2000 picks; words only use unlocked letters; damaged progress (wrong version, unlocked 0 or 37, pitch 50) is invalid.
- [x] Fail, implement, pass, commit.

### Task 4: Trainer flow

**Interfaces — Produces:**
- `enum class Screen { Start, Intro, Listen, Send, Result, Settings, ConfirmReset }`
- `enum class Action { None, BySound, EasyFirst, Listen, Send, Settings, Play, Next, Answer, Stop, PitchDown, PitchUp, TestBeep, AddLetter, StartOver, Confirm, Back }`, `struct Tap { Action action; int index; }`
- `struct View`: everything the drawing code needs
- `struct Effects { bool save, clear, beep; char play; int wpm; bool key; }`
- `class Trainer { Trainer(Progress &, Random); void tap(Tap); void sent(const char *code); const View &view(); Effects take(); }`

Rules the tests pin:
- New letters get an Intro screen before the first question, once per letter.
- Listen right: next question, letter plays. Wrong: the right letter is shown and played, only Play, Next and Stop work.
- Send right: next. Wrong: shown, played, one retry. The first try counts. A word counts as right when every letter was right at the first try. In Easy first about one in three questions is a word.
- Stop keeps the answers but adds no letter.

- [x] Write `test/test_trainer`: a perfect Listen session unlocks one letter and saves; 17 right does not, 18 does; Send never unlocks; a second tap after a wrong answer changes nothing; methods keep separate progress; start over resets only the current method and needs Confirm; at 36 letters nothing is added; the retry and word rules.
- [x] Fail, implement, pass, commit.

### Task 5: Screens and previews

**Interfaces — Produces:** `void ui::render(uint8_t *fb, const View &, const Extras &)`, `Tap ui::hit(const View &, int x, int y)`, `Changes findChanges(before, after, width, height, erase, draw)`

- [x] Write `test/test_changes`: equal pictures change nothing; only changed pixels are erased or drawn, also when their neighbour in the same byte stays; gray goes through white.
- [x] Write `test/test_ui_hit`: the centre of each button gives its action, a grid cell of a locked letter gives None.
- [x] Generate the fonts, write `ui.cpp`, render a preview of every screen and look at each.
- [x] Commit. Send Rudy the previews.

### Task 6: Firmware

- [x] `sound`: a 2 ms `esp_timer` plays the pattern, samples the button and makes the side tone. `play`, `stop`, `playing`, `setKey(on, wpm)`, `take(code)`.
- [x] `display`: erase and draw changed pixels, everything after waking and before sleeping; the sockets stay powered in between.
- [x] `touch`: read on the chip's interrupt, one tap per touch. `store`: NVS blob, `freshProgress()` if it's invalid.
- [x] `main`: loop, 5 minutes idle, battery check (empty twice in a row: save, message, sleep).
- [x] Compile and link both envs. README with wiring, flashing and the parts test; root README row. Commit, push, pull request.

### Task 7: On the board (Rudy)

- [ ] Confirm which socket is P4, which end is pin 1, and the cables. Flash `parts-test`, answer its two questions, adjust, then flash the trainer.
