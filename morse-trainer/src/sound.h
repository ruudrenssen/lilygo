// The buzzer and the Morse button. A 2 ms timer does the timing, so nothing the
// main loop does can stretch a beep or miss a press.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "morse_code.h"

namespace sound {

void begin(int pitch);
void setPitch(int hz);

// Plays after `delayMs` of silence, replacing whatever was playing.
void play(const morse::Pattern &, uint32_t delayMs);
void beep();
bool playing();

// Listens to the button once nothing is playing any more, with a side tone.
// Goes on until stop().
void listenToKey(int wpm);
void setTouchKey(bool down); // a finger on the screen, works like the button
bool awaitingKey(); // listening to the button, and nothing is playing
bool keyDown();
bool takeLetter(char *code, size_t len); // see KeyDecoder::take

// Silence, and no more listening to the button.
void stop();

} // namespace sound
