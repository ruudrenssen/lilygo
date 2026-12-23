#include <string.h>
#include <unity.h>

#include "trainer.h"

using namespace morse;

static uint32_t seed;
static uint32_t rnd(uint32_t below) {
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) % below;
}

static Progress progress;

void setUp() {
    seed = 7;
    progress = freshProgress();
}
void tearDown() {}

static int placeOf(const Trainer &t, char letter) {
    const char *order = orderOf(t.view().method);
    return (int)(strchr(order, letter) - order);
}

static void tap(Trainer &t, Action a, int index = 0) {
    Tap x;
    x.action = a;
    x.index = index;
    t.tap(x);
}

static void skipIntros(Trainer &t) {
    while (t.view().screen == Screen::Intro) tap(t, Action::Next);
}

static void answer(Trainer &t, bool right) {
    const int place = placeOf(t, t.view().letter);
    tap(t, Action::Answer, right ? place : (place + 1) % t.view().unlocked);
    if (!right) tap(t, Action::Next);
}

static void listenSession(Trainer &t, int wrong) {
    tap(t, Action::Listen);
    skipIntros(t);
    for (int i = 0; i < kSessionQuestions; i++) {
        TEST_ASSERT_EQUAL((int)Screen::Listen, (int)t.view().screen);
        TEST_ASSERT_EQUAL(i + 1, t.view().question);
        answer(t, i >= wrong);
    }
    TEST_ASSERT_EQUAL((int)Screen::Result, (int)t.view().screen);
}

static void test_new_letters_are_introduced_once() {
    Trainer t(progress, rnd);
    t.take();
    tap(t, Action::Listen);
    TEST_ASSERT_EQUAL((int)Screen::Intro, (int)t.view().screen);
    TEST_ASSERT_EQUAL_CHAR('K', t.view().letter);
    Effects e = t.take();
    TEST_ASSERT_EQUAL_CHAR('K', e.play);
    TEST_ASSERT_EQUAL(20, e.wpm);
    tap(t, Action::Next);
    TEST_ASSERT_EQUAL_CHAR('M', t.view().letter);
    tap(t, Action::Next);
    TEST_ASSERT_EQUAL((int)Screen::Listen, (int)t.view().screen);
    TEST_ASSERT_EQUAL_CHAR(t.view().letter, t.take().play);
    tap(t, Action::Stop);
    tap(t, Action::Send);
    TEST_ASSERT_EQUAL((int)Screen::Send, (int)t.view().screen); // no introductions again
}

static void test_18_right_adds_a_letter() {
    Trainer t(progress, rnd);
    listenSession(t, 2);
    TEST_ASSERT_EQUAL(18, t.view().score);
    TEST_ASSERT_TRUE(t.view().passed);
    TEST_ASSERT_EQUAL_CHAR('U', t.view().newLetter);
    TEST_ASSERT_EQUAL(3, progress.methods[0].unlocked);
    TEST_ASSERT_TRUE(t.take().save);
    tap(t, Action::Listen);
    TEST_ASSERT_EQUAL((int)Screen::Intro, (int)t.view().screen);
    TEST_ASSERT_EQUAL_CHAR('U', t.view().letter);
}

static void test_17_right_does_not() {
    Trainer t(progress, rnd);
    listenSession(t, 3);
    TEST_ASSERT_EQUAL(17, t.view().score);
    TEST_ASSERT_FALSE(t.view().passed);
    TEST_ASSERT_EQUAL(0, t.view().newLetter);
    TEST_ASSERT_EQUAL(2, progress.methods[0].unlocked);
}

static void test_all_letters_learned() {
    progress.methods[0].unlocked = progress.methods[0].introduced = kLetters;
    Trainer t(progress, rnd);
    listenSession(t, 0);
    TEST_ASSERT_EQUAL(20, t.view().score);
    TEST_ASSERT_TRUE(t.view().passed);
    TEST_ASSERT_EQUAL(0, t.view().newLetter);
    TEST_ASSERT_EQUAL(kLetters, progress.methods[0].unlocked);
    tap(t, Action::Back);
    tap(t, Action::Settings);
    tap(t, Action::AddLetter);
    TEST_ASSERT_EQUAL(kLetters, progress.methods[0].unlocked);
}

static void test_wrong_answer_waits_for_next() {
    Trainer t(progress, rnd);
    tap(t, Action::Listen);
    skipIntros(t);
    t.take();
    const char asked = t.view().letter;
    const int place = placeOf(t, asked);
    tap(t, Action::Answer, 1 - place);
    TEST_ASSERT_EQUAL((int)Verdict::Wrong, (int)t.view().verdict);
    TEST_ASSERT_EQUAL_CHAR(asked, t.view().judged);
    Effects e = t.take();
    TEST_ASSERT_TRUE(e.stop); // it may still have been playing
    TEST_ASSERT_EQUAL_CHAR(asked, e.play);
    tap(t, Action::Answer, place); // a second tap changes nothing
    TEST_ASSERT_EQUAL(1, t.view().question);
    TEST_ASSERT_EQUAL(0, t.view().score);
    TEST_ASSERT_EQUAL(1, progress.methods[0].misses[(int)Mode::Listen][place]);
    TEST_ASSERT_FALSE(t.take().redraw);
    tap(t, Action::Next);
    TEST_ASSERT_EQUAL(2, t.view().question);
    TEST_ASSERT_EQUAL((int)Verdict::None, (int)t.view().verdict);
}

static void test_locked_letter_is_no_answer() {
    Trainer t(progress, rnd);
    tap(t, Action::Listen);
    skipIntros(t);
    tap(t, Action::Answer, 5);
    tap(t, Action::Answer, -1);
    TEST_ASSERT_EQUAL(1, t.view().question);
    TEST_ASSERT_EQUAL((int)Verdict::None, (int)t.view().verdict);
}

static void test_send_gives_one_retry() {
    Trainer t(progress, rnd);
    tap(t, Action::Send);
    skipIntros(t);
    Effects e = t.take();
    TEST_ASSERT_TRUE(e.key);
    TEST_ASSERT_EQUAL(10, e.keyWpm);
    TEST_ASSERT_EQUAL(0, e.play);

    char asked = t.view().letter;
    t.sent("....");
    TEST_ASSERT_EQUAL((int)Verdict::Wrong, (int)t.view().verdict);
    TEST_ASSERT_EQUAL_CHAR('H', t.view().answered);
    TEST_ASSERT_EQUAL_CHAR(asked, t.view().letter);
    e = t.take();
    TEST_ASSERT_EQUAL_CHAR(asked, e.play);
    TEST_ASSERT_TRUE(e.key);
    t.sent(codeFor(asked)); // right the second time, but the first try counts
    TEST_ASSERT_EQUAL((int)Verdict::Right, (int)t.view().verdict);
    TEST_ASSERT_EQUAL(2, t.view().question);
    TEST_ASSERT_EQUAL(0, t.view().score);
    TEST_ASSERT_EQUAL(1, progress.methods[0].misses[(int)Mode::Send][placeOf(t, asked)]);

    asked = t.view().letter;
    t.sent("?");
    TEST_ASSERT_EQUAL(0, t.view().answered);
    t.sent("?");
    TEST_ASSERT_EQUAL((int)Verdict::Missed, (int)t.view().verdict);
    TEST_ASSERT_EQUAL_CHAR(asked, t.view().judged);
    TEST_ASSERT_EQUAL(3, t.view().question);
}

static void test_send_never_adds_letters() {
    Trainer t(progress, rnd);
    tap(t, Action::Send);
    skipIntros(t);
    for (int i = 0; i < kSessionQuestions; i++) t.sent(codeFor(t.view().letter));
    TEST_ASSERT_EQUAL((int)Screen::Result, (int)t.view().screen);
    TEST_ASSERT_EQUAL(20, t.view().score);
    TEST_ASSERT_FALSE(t.view().passed);
    TEST_ASSERT_EQUAL(2, progress.methods[0].unlocked);
    t.sent("."); // a late letter from the button
    TEST_ASSERT_EQUAL((int)Screen::Result, (int)t.view().screen);
}

static void test_words() {
    progress.method = Method::EasyFirst;
    progress.methods[1].unlocked = progress.methods[1].introduced = 12;
    Trainer t(progress, rnd);
    int words = 0, wordMistakes = 0, questions = 0;
    for (int session = 0; session < 10; session++) {
        tap(t, Action::Send);
        int expected = 0;
        while (t.view().screen == Screen::Send) {
            questions++;
            const char *word = t.view().word;
            const int question = t.view().question;
            if (!word) {
                t.sent(codeFor(t.view().letter));
                expected++;
                continue;
            }
            // Miss one letter of every other word: right on the retry, but the word doesn't count.
            const bool miss = words++ % 2;
            for (int i = 0; word[i]; i++) {
                TEST_ASSERT_EQUAL(question, t.view().question);
                TEST_ASSERT_EQUAL(i, t.view().wordPos);
                TEST_ASSERT_EQUAL_CHAR(word[i], t.view().letter);
                if (miss && i == 0) t.sent("?");
                t.sent(codeFor(word[i]));
            }
            if (miss) wordMistakes++;
            else expected++;
        }
        TEST_ASSERT_EQUAL(expected, t.view().score);
    }
    TEST_ASSERT_EQUAL(200, questions);
    TEST_ASSERT_TRUE(words > 40 && words < 95); // about one in three
    TEST_ASSERT_GREATER_THAN(0, wordMistakes);
}

static void test_no_words_by_sound() {
    progress.methods[0].unlocked = progress.methods[0].introduced = kLetters;
    Trainer t(progress, rnd);
    tap(t, Action::Send);
    while (t.view().screen == Screen::Send) {
        TEST_ASSERT_NULL(t.view().word);
        t.sent(codeFor(t.view().letter));
    }
}

static void test_methods_are_separate() {
    Trainer t(progress, rnd);
    listenSession(t, 0);
    tap(t, Action::Back);
    tap(t, Action::EasyFirst);
    TEST_ASSERT_EQUAL(2, t.view().unlocked);
    TEST_ASSERT_EQUAL((int)Method::EasyFirst, (int)progress.method);
    TEST_ASSERT_TRUE(t.take().save);
    tap(t, Action::Listen);
    TEST_ASSERT_EQUAL_CHAR('E', t.view().letter);
    TEST_ASSERT_EQUAL(5, t.take().wpm);
    tap(t, Action::Stop);
    tap(t, Action::BySound);
    TEST_ASSERT_EQUAL(3, t.view().unlocked);
}

static void test_stop_keeps_answers_but_adds_nothing() {
    Trainer t(progress, rnd);
    tap(t, Action::Listen);
    skipIntros(t);
    for (int i = 0; i < 19; i++) answer(t, i < 18);
    t.take();
    tap(t, Action::Stop);
    TEST_ASSERT_EQUAL((int)Screen::Start, (int)t.view().screen);
    TEST_ASSERT_TRUE(t.take().save);
    TEST_ASSERT_EQUAL(2, progress.methods[0].unlocked);
    TEST_ASSERT_TRUE(progress.methods[0].misses[0][0] || progress.methods[0].misses[0][1]);
}

static void test_settings() {
    Trainer t(progress, rnd);
    tap(t, Action::Settings);
    t.take();
    tap(t, Action::PitchUp);
    TEST_ASSERT_EQUAL(650, progress.pitch);
    TEST_ASSERT_TRUE(t.take().beep);
    for (int i = 0; i < 20; i++) tap(t, Action::PitchUp);
    TEST_ASSERT_EQUAL(1000, progress.pitch);
    for (int i = 0; i < 20; i++) tap(t, Action::PitchDown);
    TEST_ASSERT_EQUAL(400, progress.pitch);
    tap(t, Action::AddLetter);
    TEST_ASSERT_EQUAL(3, progress.methods[0].unlocked);
    TEST_ASSERT_EQUAL(3, t.view().unlocked);
    TEST_ASSERT_TRUE(validProgress(progress));
}

static void test_start_over_needs_confirmation() {
    progress.methods[0].unlocked = 9;
    progress.methods[1].unlocked = 8;
    Trainer t(progress, rnd);
    tap(t, Action::Confirm); // not asked yet
    tap(t, Action::Settings);
    tap(t, Action::StartOver);
    TEST_ASSERT_EQUAL(9, progress.methods[0].unlocked);
    tap(t, Action::Back);
    TEST_ASSERT_EQUAL((int)Screen::Settings, (int)t.view().screen);
    tap(t, Action::StartOver);
    tap(t, Action::Confirm);
    TEST_ASSERT_EQUAL(2, progress.methods[0].unlocked);
    TEST_ASSERT_EQUAL(8, progress.methods[1].unlocked);
    TEST_ASSERT_EQUAL((int)Screen::Start, (int)t.view().screen);
    TEST_ASSERT_TRUE(t.take().save);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_new_letters_are_introduced_once);
    RUN_TEST(test_18_right_adds_a_letter);
    RUN_TEST(test_17_right_does_not);
    RUN_TEST(test_all_letters_learned);
    RUN_TEST(test_wrong_answer_waits_for_next);
    RUN_TEST(test_locked_letter_is_no_answer);
    RUN_TEST(test_send_gives_one_retry);
    RUN_TEST(test_send_never_adds_letters);
    RUN_TEST(test_words);
    RUN_TEST(test_no_words_by_sound);
    RUN_TEST(test_methods_are_separate);
    RUN_TEST(test_stop_keeps_answers_but_adds_nothing);
    RUN_TEST(test_settings);
    RUN_TEST(test_start_over_needs_confirmation);
    return UNITY_END();
}
