#include <string.h>
#include <unity.h>

#include <initializer_list>

#include "lesson.h"

using namespace morse;

static uint32_t seed;
static uint32_t rnd(uint32_t below) {
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) % below;
}

void setUp() { seed = 42; }
void tearDown() {}

static void test_orders() {
    for (Method m : {Method::BySound, Method::EasyFirst}) {
        TEST_ASSERT_EQUAL(kLetters, (int)strlen(orderOf(m)));
        for (char c = 'A'; c <= 'Z'; c++) TEST_ASSERT_NOT_NULL(strchr(orderOf(m), c));
        for (char c = '0'; c <= '9'; c++) TEST_ASSERT_NOT_NULL(strchr(orderOf(m), c));
    }
    TEST_ASSERT_EQUAL_STRING_LEN("KMURE", orderOf(Method::BySound), 5);
    TEST_ASSERT_EQUAL_STRING_LEN("ETIAN", orderOf(Method::EasyFirst), 5);
}

static void test_speeds() {
    TEST_ASSERT_EQUAL(20, listenWpm(Method::BySound, 2));
    TEST_ASSERT_EQUAL(10, sendWpm(Method::BySound, 2));
    TEST_ASSERT_EQUAL(5, listenWpm(Method::EasyFirst, 2));
    TEST_ASSERT_EQUAL(5, listenWpm(Method::EasyFirst, 3));
    TEST_ASSERT_EQUAL(6, listenWpm(Method::EasyFirst, 4));
    TEST_ASSERT_EQUAL(20, listenWpm(Method::EasyFirst, 32));
    TEST_ASSERT_EQUAL(20, listenWpm(Method::EasyFirst, 36));
    TEST_ASSERT_EQUAL(6, sendWpm(Method::EasyFirst, 4));
    TEST_ASSERT_EQUAL(10, sendWpm(Method::EasyFirst, 36));
}

static void test_weights() {
    MethodProgress p = freshMethod();
    p.unlocked = 5;
    TEST_ASSERT_EQUAL(1, letterWeight(p, Mode::Listen, 0));
    TEST_ASSERT_EQUAL(3, letterWeight(p, Mode::Listen, 4));
    recordAnswer(p, Mode::Listen, 0, false);
    recordAnswer(p, Mode::Listen, 0, false);
    TEST_ASSERT_EQUAL(3, letterWeight(p, Mode::Listen, 0));
    TEST_ASSERT_EQUAL(1, letterWeight(p, Mode::Send, 0)); // hearing and sending apart
    for (int i = 0; i < 9; i++) recordAnswer(p, Mode::Listen, 0, true);
    TEST_ASSERT_EQUAL(2, letterWeight(p, Mode::Listen, 0));
    recordAnswer(p, Mode::Listen, 0, true); // both misses are older than 10 answers now
    TEST_ASSERT_EQUAL(1, letterWeight(p, Mode::Listen, 0));
}

static void test_picks() {
    for (int unlocked : {2, 7, 36}) {
        MethodProgress p = freshMethod();
        p.unlocked = (uint8_t)unlocked;
        int count[kLetters] = {}, a = -1, b = -1;
        for (int i = 0; i < 2000; i++) {
            const int pick = pickLetter(p, Mode::Listen, a, b, rnd);
            TEST_ASSERT_TRUE(pick >= 0 && pick < unlocked);
            TEST_ASSERT_FALSE(pick == a && pick == b);
            count[pick]++;
            b = a;
            a = pick;
        }
        for (int i = 0; i < unlocked; i++) TEST_ASSERT_GREATER_THAN(0, count[i]);
        TEST_ASSERT_GREATER_THAN(count[0], count[unlocked - 1]); // the newest comes up more
    }
}

static void test_words() {
    MethodProgress p = freshMethod();
    TEST_ASSERT_NULL(pickWord(p, nullptr, rnd)); // E and T: too few words
    for (int unlocked = 4; unlocked <= kLetters; unlocked++) {
        p.unlocked = (uint8_t)unlocked;
        const char *last = nullptr;
        for (int i = 0; i < 100; i++) {
            const char *w = pickWord(p, last, rnd);
            TEST_ASSERT_NOT_NULL(w);
            TEST_ASSERT_TRUE(w != last);
            TEST_ASSERT_TRUE(strlen(w) >= 2 && strlen(w) <= 5);
            for (const char *c = w; *c; c++)
                TEST_ASSERT_LESS_THAN(unlocked, (int)(strchr(orderOf(Method::EasyFirst), *c) - orderOf(Method::EasyFirst)));
            last = w;
        }
    }
}

static void test_valid_progress() {
    Progress p = freshProgress();
    TEST_ASSERT_TRUE(validProgress(p));
    TEST_ASSERT_EQUAL(2, p.methods[1].unlocked);
    TEST_ASSERT_EQUAL(600, p.pitch);
    p.version = 9;
    TEST_ASSERT_FALSE(validProgress(p));
    for (int bad : {0, 1, 37, 255}) {
        p = freshProgress();
        p.methods[1].unlocked = (uint8_t)bad;
        TEST_ASSERT_FALSE(validProgress(p));
    }
    p = freshProgress();
    p.methods[0].introduced = 3;
    TEST_ASSERT_FALSE(validProgress(p));
    p = freshProgress();
    p.pitch = 50;
    TEST_ASSERT_FALSE(validProgress(p));
    p = freshProgress();
    p.method = (Method)7;
    TEST_ASSERT_FALSE(validProgress(p));
    memset(&p, 0xFF, sizeof p); // erased flash
    TEST_ASSERT_FALSE(validProgress(p));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_orders);
    RUN_TEST(test_speeds);
    RUN_TEST(test_weights);
    RUN_TEST(test_picks);
    RUN_TEST(test_words);
    RUN_TEST(test_valid_progress);
    return UNITY_END();
}
