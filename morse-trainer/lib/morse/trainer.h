// The trainer itself: which screen is showing, and what a tap or a sent letter
// does. Knows nothing about the panel, the buzzer or the clock.
#pragma once

#include <stdint.h>

#include "lesson.h"

namespace morse {

enum class Screen : uint8_t { Start, Intro, Listen, Send, Result, Settings, ConfirmReset };

enum class Action : uint8_t {
    None,
    BySound,   // start screen: switch method
    EasyFirst,
    Listen,    // start a session
    Send,
    Settings,
    Play,      // hear the letter again
    Next,
    Answer,    // Tap::index = place of the letter in orderOf()
    Stop,
    PitchDown,
    PitchUp,
    TestBeep,
    AddLetter,
    StartOver,
    Confirm,
    Back,
};

struct Tap {
    Action action = Action::None;
    int index = 0;
};

// What the last answer was, shown with the current question.
enum class Verdict : uint8_t {
    None,
    Right,    // and on to the next letter
    Wrong,    // Listen: waits for Next. Send: once more
    Missed,   // Send: wrong twice, on to the next letter
};

// Everything there is to draw.
struct View {
    Screen screen = Screen::Start;
    Method method = Method::BySound;
    Mode mode = Mode::Listen;
    int unlocked = 0;
    int pitch = 0;

    char letter = 0;          // Intro, Listen, Send: the letter it's about
    int question = 0;         // 1-20
    const char *word = nullptr; // Send: the word being sent, or nullptr for a single letter
    int wordPos = 0;          // and the letter in it

    Verdict verdict = Verdict::None;
    char judged = 0;          // the letter `verdict` is about
    char answered = 0;        // what you tapped or sent; 0 = not a letter

    int score = 0;            // Result
    bool passed = false;      // Result: enough for a new letter
    char newLetter = 0;       // Result: the letter you get, 0 if none
};

// What the hardware has to do after a call. In this order: save, draw, sound, key.
struct Effects {
    bool save = false;
    bool redraw = false;
    bool clear = false; // redraw the whole panel, against ghosting
    bool stop = false;  // silence whatever is playing
    char play = 0;      // play this letter
    int wpm = 0;        // at this speed
    bool beep = false;  // short beep at View::pitch
    bool key = false;   // listen to the button afterwards, at keyWpm
    int keyWpm = 0;
};

class Trainer {
public:
    // `progress` must be valid and outlive the trainer.
    Trainer(Progress &progress, Random random);

    void tap(Tap);
    void sent(const char *code); // a letter from the button: dots and dashes, or "?"
    void goHome();               // back to the start screen from anywhere, before sleeping

    const View &view() const { return view_; }
    Effects take();

private:
    MethodProgress &mine() { return progress_.methods[(int)progress_.method]; }
    int indexOf(char letter) const;
    void show(Screen);
    void play(char letter);
    void begin(Mode);
    void introOrQuestion();
    void nextQuestion();
    void advance();
    void finish();
    void listenAnswer(int index);
    void adjustPitch(int by);
    void waitForKey();

    Progress &progress_;
    Random random_;
    View view_;
    Effects effects_;
    int last_ = -1, beforeLast_ = -1;
    const char *lastWord_ = nullptr;
    bool retry_ = false;     // Send: this is the second try
    bool clean_ = true;      // no mistakes in this question so far
};

} // namespace morse
