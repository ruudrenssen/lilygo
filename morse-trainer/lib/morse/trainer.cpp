#include "trainer.h"

#include <string.h>

namespace morse {

Trainer::Trainer(Progress &progress, Random random) : progress_(progress), random_(random) {
    show(Screen::Start);
}

Effects Trainer::take() {
    const Effects e = effects_;
    effects_ = Effects();
    return e;
}

int Trainer::indexOf(char letter) const {
    const char *order = orderOf(progress_.method);
    return (int)(strchr(order, letter) - order);
}

// Switches screen and forgets what the previous one was showing.
void Trainer::show(Screen s) {
    const Mode mode = view_.mode;
    view_ = View();
    view_.screen = s;
    view_.mode = mode;
    view_.method = progress_.method;
    view_.unlocked = mine().unlocked;
    view_.pitch = progress_.pitch;
    effects_.redraw = effects_.clear = effects_.stop = true;
    effects_.play = 0;
    effects_.key = effects_.beep = false;
}

void Trainer::play(char letter) {
    effects_.play = letter;
    effects_.wpm = listenWpm(progress_.method, mine().unlocked);
}

void Trainer::waitForKey() {
    effects_.key = true;
    effects_.keyWpm = sendWpm(progress_.method, mine().unlocked);
}

void Trainer::begin(Mode mode) {
    view_.mode = mode;
    introOrQuestion();
}

// New letters are introduced one by one before the first question.
void Trainer::introOrQuestion() {
    if (mine().introduced < mine().unlocked) {
        show(Screen::Intro);
        view_.letter = orderOf(progress_.method)[mine().introduced];
        play(view_.letter);
        return;
    }
    show(view_.mode == Mode::Listen ? Screen::Listen : Screen::Send);
    last_ = beforeLast_ = -1;
    lastWord_ = nullptr;
    nextQuestion();
}

void Trainer::nextQuestion() {
    if (view_.question == kSessionQuestions) {
        finish();
        return;
    }
    view_.question++;
    view_.word = nullptr;
    view_.wordPos = 0;
    retry_ = false;
    clean_ = true;
    effects_.redraw = true;
    if (view_.mode == Mode::Send && progress_.method == Method::EasyFirst && random_(3) == 0) {
        view_.word = pickWord(mine(), lastWord_, random_);
        if (view_.word) lastWord_ = view_.word;
    }
    if (view_.word) {
        view_.letter = view_.word[0];
    } else {
        const int pick = pickLetter(mine(), view_.mode, last_, beforeLast_, random_);
        beforeLast_ = last_;
        last_ = pick;
        view_.letter = orderOf(progress_.method)[pick];
    }
    if (view_.mode == Mode::Listen) play(view_.letter);
    else waitForKey();
}

// Send: on to the next letter of the word, or the next question.
void Trainer::advance() {
    retry_ = false;
    if (view_.word && view_.word[view_.wordPos + 1]) {
        view_.wordPos++;
        view_.letter = view_.word[view_.wordPos];
        effects_.redraw = true;
        waitForKey();
        return;
    }
    if (clean_) view_.score++;
    nextQuestion();
}

void Trainer::finish() {
    const int score = view_.score;
    const bool passed = view_.mode == Mode::Listen && score >= kPassScore;
    char newLetter = 0;
    if (passed && mine().unlocked < kLetters) {
        newLetter = orderOf(progress_.method)[mine().unlocked];
        mine().unlocked++;
    }
    show(Screen::Result);
    view_.score = score;
    view_.passed = passed;
    view_.newLetter = newLetter;
    effects_.save = true;
}

void Trainer::listenAnswer(int index) {
    if (view_.verdict == Verdict::Wrong || index < 0 || index >= mine().unlocked) return;
    const int asked = indexOf(view_.letter);
    const bool right = index == asked;
    recordAnswer(mine(), Mode::Listen, asked, right);
    view_.verdict = right ? Verdict::Right : Verdict::Wrong;
    view_.judged = view_.letter;
    view_.answered = orderOf(progress_.method)[index];
    effects_.stop = true;
    if (right) {
        view_.score++;
        nextQuestion();
    } else {
        effects_.redraw = true;
        play(view_.letter);
    }
}

void Trainer::sent(const char *code) {
    if (view_.screen != Screen::Send) return;
    const char got = letterFor(code);
    const bool right = got == view_.letter;
    if (!retry_) recordAnswer(mine(), Mode::Send, indexOf(view_.letter), right);
    if (!right) clean_ = false;
    view_.judged = view_.letter;
    view_.answered = got;
    if (right) {
        view_.verdict = Verdict::Right;
        advance();
    } else if (retry_) {
        view_.verdict = Verdict::Missed;
        advance();
    } else {
        view_.verdict = Verdict::Wrong;
        retry_ = true;
        effects_.redraw = true;
        play(view_.letter);
        waitForKey();
    }
}

void Trainer::goHome() {
    show(Screen::Start);
    effects_.save = true;
}

void Trainer::adjustPitch(int by) {
    const int pitch = progress_.pitch + by;
    if (pitch >= kMinPitch && pitch <= kMaxPitch) {
        progress_.pitch = (uint16_t)pitch;
        view_.pitch = pitch;
        effects_.redraw = effects_.save = true;
    }
    effects_.beep = true;
}

void Trainer::tap(Tap t) {
    const Screen s = view_.screen;
    switch (t.action) {
    case Action::None: break;
    case Action::BySound:
    case Action::EasyFirst: {
        const Method m = t.action == Action::BySound ? Method::BySound : Method::EasyFirst;
        if (s != Screen::Start || m == progress_.method) break;
        progress_.method = m;
        show(Screen::Start);
        effects_.clear = false;
        effects_.save = true;
        break;
    }
    case Action::Listen:
        if (s == Screen::Start || s == Screen::Result) begin(Mode::Listen);
        break;
    case Action::Send:
        if (s == Screen::Start || s == Screen::Result) begin(Mode::Send);
        break;
    case Action::Settings:
        if (s == Screen::Start) show(Screen::Settings);
        break;
    case Action::Play:
        if (s == Screen::Intro || s == Screen::Listen) play(view_.letter);
        break;
    case Action::Next:
        if (s == Screen::Intro) {
            mine().introduced++;
            effects_.save = true;
            introOrQuestion();
        } else if (s == Screen::Listen && view_.verdict == Verdict::Wrong) {
            view_.verdict = Verdict::None;
            effects_.stop = true;
            nextQuestion();
        }
        break;
    case Action::Answer:
        if (s == Screen::Listen) listenAnswer(t.index);
        break;
    case Action::Stop:
        if (s == Screen::Intro || s == Screen::Listen || s == Screen::Send) goHome();
        break;
    case Action::PitchDown:
        if (s == Screen::Settings) adjustPitch(-kPitchStep);
        break;
    case Action::PitchUp:
        if (s == Screen::Settings) adjustPitch(kPitchStep);
        break;
    case Action::TestBeep:
        if (s == Screen::Settings) effects_.beep = true;
        break;
    case Action::AddLetter:
        if (s == Screen::Settings && mine().unlocked < kLetters) {
            mine().unlocked++;
            view_.unlocked = mine().unlocked;
            effects_.redraw = effects_.save = true;
        }
        break;
    case Action::StartOver:
        if (s == Screen::Settings) show(Screen::ConfirmReset);
        break;
    case Action::Confirm:
        if (s == Screen::ConfirmReset) {
            mine() = freshMethod();
            show(Screen::Start);
            effects_.save = true;
        }
        break;
    case Action::Back:
        if (s == Screen::ConfirmReset) show(Screen::Settings);
        else if (s == Screen::Settings || s == Screen::Result) show(Screen::Start);
        break;
    }
}

} // namespace morse
