#include <string.h>
#include <unity.h>

#include "morse_code.h"

using namespace morse;

void setUp() {}
void tearDown() {}

static const char kAll[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

static void test_table() {
    TEST_ASSERT_EQUAL_STRING("-.-", codeFor('K'));
    TEST_ASSERT_EQUAL_STRING("--.-", codeFor('Q'));
    TEST_ASSERT_EQUAL_STRING("-----", codeFor('0'));
    TEST_ASSERT_EQUAL_STRING("....-", codeFor('4'));
    TEST_ASSERT_NULL(codeFor('?'));
    TEST_ASSERT_NULL(codeFor('k'));
    TEST_ASSERT_EQUAL(0, letterFor("......"));
    TEST_ASSERT_EQUAL(0, letterFor(""));
}

// Finding a letter back by its code only works for all 36 if the codes are unique.
static void test_round_trip() {
    TEST_ASSERT_EQUAL(kLetters, (int)strlen(kAll));
    for (const char *c = kAll; *c; c++) TEST_ASSERT_EQUAL_CHAR(*c, letterFor(codeFor(*c)));
}

static void test_patterns() {
    const Pattern k = patternFor('K', 20);
    const uint16_t want[] = {180, 60, 60, 60, 180};
    TEST_ASSERT_EQUAL(5, k.count);
    TEST_ASSERT_EQUAL_UINT16_ARRAY(want, k.ms, 5);
    const Pattern e = patternFor('E', 5);
    TEST_ASSERT_EQUAL(1, e.count);
    TEST_ASSERT_EQUAL(240, e.ms[0]);
    TEST_ASSERT_EQUAL(9, patternFor('0', 20).count);
    TEST_ASSERT_EQUAL(0, patternFor('?', 20).count);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_table);
    RUN_TEST(test_round_trip);
    RUN_TEST(test_patterns);
    return UNITY_END();
}
