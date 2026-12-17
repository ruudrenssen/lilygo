// Just enough Arduino for Adafruit GFX to compile on a computer (previews only).
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define PROGMEM
typedef bool boolean;
#include "Print.h"

class __FlashStringHelper;
class String {
public:
    String(const char *s = "") : s_(s) {}
    unsigned length() const { return (unsigned)strlen(s_); }
    const char *c_str() const { return s_; }
private:
    const char *s_;
};
