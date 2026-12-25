#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "epd_driver.h"
#include "fonts/letter110.h"
#include "fonts/text13.h"
#include "fonts/text16.h"
#include "fonts/text16b.h"
#include "fonts/text24b.h"
#include "layout.h"
#include "screen_text.h"

namespace ui {

namespace {

using namespace morse;

// 4-bit gray levels: 0 = black, 15 = white.
constexpr uint8_t kBlack = 0, kGray = 6, kLight = 10, kWhite = 15;
constexpr int kLeft = 40, kRight = 920, kCenter = EPD_WIDTH / 2;
constexpr int kTitleBaseline = 60, kStripBaseline = 66;

const GFXfont *const kNote = &Text13;
const GFXfont *const kBody = &Text16;
const GFXfont *const kBold = &Text16b;
const GFXfont *const kHeading = &Text24b;
const GFXfont *const kBig = &Letter110; // A-Z and 0-9 only

inline uint8_t c8(uint8_t level4) { return (uint8_t)(level4 * 17); }

// ------------------------------------------------------------ text and shapes

int textWidth(const GFXfont *f, const char *s) {
    int32_t x = 0, y = 300, x1, y1, w = 0, h;
    if (*s) get_text_bounds(f, s, &x, &y, &x1, &y1, &w, &h, nullptr);
    return w;
}

// Draws text with its baseline at y. Returns the x after the text.
int text(uint8_t *fb, const GFXfont *f, int x, int y, const char *s, uint8_t fg = kBlack, uint8_t bg = kWhite) {
    FontProperties p = {};
    p.fg_color = fg;
    p.bg_color = bg;
    p.fallback_glyph = '?';
    int32_t cx = x, cy = y;
    if (*s) write_mode(f, s, &cx, &cy, fb, BLACK_ON_WHITE, &p);
    return cx;
}

void textCenter(uint8_t *fb, const GFXfont *f, int cx, int y, const char *s, uint8_t fg = kBlack, uint8_t bg = kWhite) {
    text(fb, f, cx - textWidth(f, s) / 2, y, s, fg, bg);
}

void textRight(uint8_t *fb, const GFXfont *f, int right, int y, const char *s, uint8_t fg = kBlack) {
    text(fb, f, right - textWidth(f, s), y, s, fg);
}

void frame(uint8_t *fb, const Rect &r, int thickness, uint8_t level) {
    for (int i = 0; i < thickness; i++) epd_draw_rect(r.x + i, r.y + i, r.w - 2 * i, r.h - 2 * i, c8(level), fb);
}

// A horizontal bar with round ends; as wide as it is high it's a disc.
void pill(uint8_t *fb, int x, int y, int w, int h, uint8_t level) {
    for (int row = 0; row < h; row++) {
        const int d = 2 * row + 1 - h; // twice the distance to the middle row
        int inset = 0;
        while ((h - 2 * inset) * (h - 2 * inset) + d * d > h * h) inset++;
        epd_fill_rect(x + inset, y + row, w - 2 * inset, 1, c8(level), fb);
    }
}

// Dots and dashes, `size` high, centred on cy. Returns the x after them.
int codeWidth(const char *code, int size) {
    int w = -size;
    for (; *code; code++) w += (*code == '-' ? 3 : 1) * size + size;
    return w;
}

int drawCode(uint8_t *fb, const char *code, int x, int cy, int size, uint8_t level = kBlack) {
    for (; *code; code++) {
        const int w = (*code == '-' ? 3 : 1) * size;
        pill(fb, x, cy - size / 2, w, size, level);
        x += w + size;
    }
    return x - size;
}

// ------------------------------------------------------------ parts

const char *nameOf(Method m) { return m == Method::BySound ? text::kBySound : text::kEasyFirst; }

const char *labelOf(const View &v, Action a) {
    switch (a) {
    case Action::BySound: return text::kBySound;
    case Action::EasyFirst: return text::kEasyFirst;
    case Action::Listen: return v.screen == Screen::Result ? text::kAgain : text::kListen;
    case Action::Send: return v.screen == Screen::Result ? text::kAgain : text::kSend;
    case Action::Settings: return text::kSettings;
    case Action::Play: return text::kPlay;
    case Action::Next: return text::kNext;
    case Action::Stop: return text::kStop;
    case Action::PitchDown: return "-";
    case Action::PitchUp: return "+";
    case Action::TestBeep: return text::kTestBeep;
    case Action::AddLetter: return text::kAddLetter;
    case Action::StartOver: return text::kStartOver;
    case Action::Confirm: return text::kConfirm;
    case Action::Back:
        return v.screen == Screen::Result ? text::kDone : v.screen == Screen::ConfirmReset ? text::kKeep : text::kBack;
    case Action::Answer:
    case Action::None: break;
    }
    return "";
}

// Black: the chosen method, and what you most likely want to tap.
bool isFilled(const View &v, Action a) {
    switch (a) {
    case Action::BySound: return v.method == Method::BySound;
    case Action::EasyFirst: return v.method == Method::EasyFirst;
    case Action::Listen:
    case Action::Send: return v.screen == Screen::Result;
    case Action::Next: return true;
    default: return false;
    }
}

void drawButtons(uint8_t *fb, const View &v) {
    Button buttons[kMaxButtons];
    const int n = buttonsOf(v, buttons);
    for (int i = 0; i < n; i++) {
        const Rect &r = buttons[i].at;
        const Action a = buttons[i].action;
        const bool filled = buttons[i].enabled && isFilled(v, a);
        const uint8_t level = buttons[i].enabled ? kBlack : kLight;
        const bool large = r.h > 80 || a == Action::PitchDown || a == Action::PitchUp;
        if (filled) epd_fill_rect(r.x, r.y, r.w, r.h, c8(kBlack), fb);
        else frame(fb, r, 3, level);
        textCenter(fb, large ? kHeading : kBold, r.x + r.w / 2, r.y + r.h / 2 + (large ? 17 : 12), labelOf(v, a),
                   filled ? kWhite : level, filled ? kBlack : kWhite);
    }
}

void drawBattery(uint8_t *fb, const home::BatteryView &b) {
    using home::BatteryState;
    if (b.state == BatteryState::None || b.state == BatteryState::Empty) return;
    const int w = 60, h = 30, x = kRight - 5 - w, y = 36;
    frame(fb, {x, y, w, h}, 3, kBlack);
    epd_fill_rect(x + w, y + (h - 12) / 2, 5, 12, c8(kBlack), fb);
    const int percent = b.state == BatteryState::Full ? 100 : b.percent;
    epd_fill_rect(x + 5, y + 5, (w - 10) * percent / 100, h - 10, c8(kBlack), fb);
    char label[16];
    if (b.state == BatteryState::Charging) snprintf(label, sizeof label, "%s", text::kCharging);
    else snprintf(label, sizeof label, "%d%%", percent);
    textRight(fb, kNote, x - 12, y + 25, label);
}

void drawLetters(uint8_t *fb, const View &v) {
    const char *order = orderOf(v.method);
    constexpr int kPerRow = 18, kPitch = 49;
    for (int i = 0; i < v.unlocked; i++) {
        const char s[2] = {order[i], 0};
        textCenter(fb, kHeading, kLeft + 20 + (i % kPerRow) * kPitch, 266 + (i / kPerRow) * 52, s);
    }
}

// ------------------------------------------------------------ screens

void drawStart(uint8_t *fb, const View &v, const Extras &x) {
    text(fb, kHeading, kLeft, kTitleBaseline, text::kTitle);
    drawBattery(fb, x.battery);
    char line[64];
    text(fb, kBody, kLeft, 212, text::kYourLetters);
    snprintf(line, sizeof line, text::kCount, v.unlocked, kLetters);
    textRight(fb, kBody, kRight, 212, line);
    drawLetters(fb, v);
    snprintf(line, sizeof line, text::kSpeed, listenWpm(v.method, v.unlocked));
    text(fb, kNote, kLeft, 500, line);
}

void drawIntro(uint8_t *fb, const View &v) {
    text(fb, kHeading, kLeft, kTitleBaseline, text::kNewLetter);
    const char s[2] = {v.letter, 0};
    textCenter(fb, kBig, kCenter, 290, s);
    const char *code = codeFor(v.letter);
    drawCode(fb, code, kCenter - codeWidth(code, 28) / 2, 370, 28);
}

// The line at the top of a question: how the last answer went, or what to do.
void drawStrip(uint8_t *fb, const View &v) {
    char line[48];
    snprintf(line, sizeof line, text::kCount, v.question, kSessionQuestions);
    textRight(fb, kBody, kRight, kStripBaseline, line);

    int x = kLeft;
    const char *lead = nullptr;
    switch (v.verdict) {
    case Verdict::None:
        text(fb, kBody, kLeft, kStripBaseline,
             v.screen == Screen::Listen ? text::kWhichLetter : v.word ? text::kSendWord : text::kSendLetter);
        return;
    case Verdict::Right: lead = text::kRight; break;
    case Verdict::Missed: lead = text::kMissed; break;
    case Verdict::Wrong: lead = v.screen == Screen::Listen ? text::kThatWas : text::kOnceMore; break;
    }
    if (v.screen == Screen::Send && v.verdict == Verdict::Wrong) {
        if (v.answered) snprintf(line, sizeof line, text::kYouSent, v.answered);
        else snprintf(line, sizeof line, "%s", text::kNoLetter);
        x = text(fb, kBody, x, kStripBaseline, line) + 12;
    }
    x = text(fb, kBody, x, kStripBaseline, lead) + 14;
    const char s[2] = {v.judged, 0};
    x = text(fb, kHeading, x, kStripBaseline + 3, s) + 18;
    x = drawCode(fb, codeFor(v.judged), x, kStripBaseline - 12, 14) + 30;
    if (v.screen == Screen::Listen && v.verdict == Verdict::Wrong) {
        snprintf(line, sizeof line, text::kYouTapped, v.answered);
        text(fb, kBody, x, kStripBaseline, line, kGray);
    }
}

void drawListen(uint8_t *fb, const View &v) {
    drawStrip(fb, v);
    for (const char *c = orderOf(v.method); *c; c++) {
        const Rect r = keyOf(*c);
        const bool marked = v.verdict == Verdict::Wrong && *c == v.judged;
        const uint8_t level = marked || keyEnabled(v, *c) ? kBlack : kLight;
        if (marked) epd_fill_rect(r.x, r.y, r.w, r.h, c8(kBlack), fb);
        else frame(fb, r, 2, level);
        const char s[2] = {*c, 0};
        textCenter(fb, kHeading, r.x + r.w / 2, r.y + r.h / 2 + 17, s, marked ? kWhite : level,
                   marked ? kBlack : kWhite);
    }
}

void drawSend(uint8_t *fb, const View &v) {
    drawStrip(fb, v);
    constexpr int kBaseline = 340, kGap = 14;
    const char single[2] = {v.letter, 0};
    const char *word = v.word ? v.word : single;
    int total = -kGap;
    for (const char *c = word; *c; c++) {
        const char s[2] = {*c, 0};
        total += textWidth(kBig, s) + kGap;
    }
    int x = kCenter - total / 2;
    for (int i = 0; word[i]; i++) {
        const char s[2] = {word[i], 0};
        const int w = textWidth(kBig, s);
        const bool current = i == v.wordPos;
        text(fb, kBig, x, kBaseline, s, current ? kBlack : kLight);
        if (v.word && current) epd_fill_rect(x, kBaseline + 24, w, 8, c8(kBlack), fb);
        x += w + kGap;
    }
    const Rect dash = beatDash(0); // the metronome at rest
    epd_fill_rect(dash.x, dash.y, dash.w, dash.h, c8(kBlack), fb);
}

void drawResult(uint8_t *fb, const View &v) {
    char line[64];
    snprintf(line, sizeof line, text::kScore, v.score, kSessionQuestions);
    textCenter(fb, kHeading, kCenter, 110, line);
    if (v.newLetter) {
        textCenter(fb, kBody, kCenter, 180, text::kUnlocked);
        const char s[2] = {v.newLetter, 0};
        textCenter(fb, kBig, kCenter, 390, s);
        return;
    }
    if (v.mode == Mode::Send) snprintf(line, sizeof line, "%s", text::kSendDone);
    else if (v.passed) snprintf(line, sizeof line, "%s", text::kAllDone);
    else snprintf(line, sizeof line, text::kNotYet, kPassScore);
    textCenter(fb, kBody, kCenter, 270, line);
}

void drawSettings(uint8_t *fb, const View &v) {
    char line[64];
    text(fb, kHeading, kLeft, kTitleBaseline, text::kSettings);
    text(fb, kBody, kLeft, 170, text::kPitch);
    snprintf(line, sizeof line, text::kHertz, v.pitch);
    textCenter(fb, kBold, 480, 170, line);
    snprintf(line, sizeof line, text::kLettersOf, nameOf(v.method), v.unlocked, kLetters);
    text(fb, kBody, kLeft, 280, line);
    text(fb, kBody, kLeft, 390, text::kForget);
}

void drawConfirm(uint8_t *fb, const View &v) {
    char line[64];
    textCenter(fb, kHeading, kCenter, 190, text::kConfirmTitle);
    snprintf(line, sizeof line, text::kConfirmBody, nameOf(v.method));
    textCenter(fb, kBody, kCenter, 260, line);
    textCenter(fb, kBody, kCenter, 305, text::kConfirmOther);
}

} // namespace

void render(uint8_t *fb, const View &v, const Extras &x) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    switch (v.screen) {
    case Screen::Start: drawStart(fb, v, x); break;
    case Screen::Intro: drawIntro(fb, v); break;
    case Screen::Listen: drawListen(fb, v); break;
    case Screen::Send: drawSend(fb, v); break;
    case Screen::Result: drawResult(fb, v); break;
    case Screen::Settings: drawSettings(fb, v); break;
    case Screen::ConfirmReset: drawConfirm(fb, v); break;
    }
    drawButtons(fb, v);
}

void renderMessage(uint8_t *fb, const char *title, const char *detail) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    textCenter(fb, kHeading, kCenter, 260, title);
    textCenter(fb, kBody, kCenter, 320, detail);
}

// Nothing on it looks like a button: touch doesn't work while the board sleeps.
void renderAsleep(uint8_t *fb) {
    memset(fb, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);
    pill(fb, kCenter - 80, 90, 160, 160, kBlack); // a moon: a disc with a bite out of it
    pill(fb, kCenter - 32, 78, 136, 136, kWhite);
    textCenter(fb, kHeading, kCenter, 350, text::kAsleep);
    textCenter(fb, kBody, kCenter, 410, text::kWake);
}

} // namespace ui
