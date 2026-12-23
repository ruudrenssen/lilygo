// Renders every screen to images, so layout changes can be checked without
// flashing the board. See tools/preview/build.sh.
#include <stdio.h>
#include <vector>

#include "epd_driver.h"
#include "screen_text.h"
#include "ui.h"

using namespace morse;

static const char *dir = ".";
static std::vector<uint8_t> fb(EPD_WIDTH * EPD_HEIGHT / 2);

static void save(const char *name) {
    char path[512];
    snprintf(path, sizeof path, "%s/%s.pgm", dir, name);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P5\n%d %d\n255\n", EPD_WIDTH, EPD_HEIGHT);
    for (int y = 0; y < EPD_HEIGHT; y++)
        for (int x = 0; x < EPD_WIDTH; x++) {
            const uint8_t b = fb[y * EPD_WIDTH / 2 + x / 2];
            fputc(((x % 2) ? (b >> 4) : (b & 0x0F)) * 17, f);
        }
    fclose(f);
}

static ui::Extras extras;

static View viewOf(Screen s, int unlocked) {
    View v;
    v.screen = s;
    v.unlocked = unlocked;
    v.pitch = kStartPitch;
    v.question = 5;
    v.letter = 'K';
    return v;
}

static void draw(const char *name, const View &v) {
    ui::render(fb.data(), v, extras);
    save(name);
}

int main(int argc, char **argv) {
    if (argc > 1) dir = argv[1];
    extras.battery = {home::BatteryState::Level, 85};

    draw("start", viewOf(Screen::Start, 3));
    View v = viewOf(Screen::Start, 36);
    v.method = Method::EasyFirst;
    extras.battery = {home::BatteryState::Charging, 40};
    draw("start-all-letters", v);
    extras.battery = {home::BatteryState::Level, 85};
    extras.asleep = true;
    draw("start-asleep", viewOf(Screen::Start, 3));
    extras.asleep = false;

    v = viewOf(Screen::Intro, 3);
    v.letter = 'U';
    draw("intro", v);
    v.letter = '0'; // the longest code
    draw("intro-zero", v);

    v = viewOf(Screen::Listen, 5);
    v.question = 1;
    draw("listen", v);
    v.question = 6;
    v.verdict = Verdict::Right;
    v.judged = 'K';
    draw("listen-right", v);
    v.verdict = Verdict::Wrong;
    v.answered = 'R';
    draw("listen-wrong", v);
    v = viewOf(Screen::Listen, 36);
    v.verdict = Verdict::Wrong;
    v.judged = '0';
    v.answered = 'W';
    draw("listen-all-letters", v);

    v = viewOf(Screen::Send, 5);
    v.mode = Mode::Send;
    v.question = 1;
    draw("send", v);
    v.verdict = Verdict::Wrong;
    v.judged = 'K';
    v.answered = 'N';
    draw("send-wrong", v);
    v.letter = v.judged = '0';
    v.answered = 0;
    draw("send-not-a-letter", v);
    v.verdict = Verdict::Missed;
    v.letter = 'M';
    draw("send-missed", v);
    v = viewOf(Screen::Send, 14);
    v.method = Method::EasyFirst;
    v.mode = Mode::Send;
    v.word = "WATER"; // the widest word
    v.wordPos = 1;
    v.letter = 'A';
    v.verdict = Verdict::Right;
    v.judged = 'W';
    draw("send-word", v);

    v = viewOf(Screen::Result, 3);
    v.score = 19;
    v.passed = true;
    v.newLetter = 'U';
    draw("result-new-letter", v);
    v.score = 14;
    v.passed = false;
    v.newLetter = 0;
    draw("result-not-yet", v);
    v.mode = Mode::Send;
    draw("result-send", v);
    v.mode = Mode::Listen;
    v.passed = true;
    v.score = 20;
    draw("result-all-letters", v);

    draw("settings", viewOf(Screen::Settings, 3));
    draw("confirm", viewOf(Screen::ConfirmReset, 3));
    ui::renderMessage(fb.data(), text::kBatteryEmpty, text::kBatteryEmptyHint);
    save("battery-empty");
    return 0;
}
