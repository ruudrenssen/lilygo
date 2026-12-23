#include "lesson.h"

#include <string.h>

namespace morse {

namespace {

const char *const kOrders[kMethods] = {"KMURESNAPTLWIJZFOYVG5Q92H38B47C1D60X",
                                       "ETIANMSURWDKGOHVFLPJBXCYZQ1234567890"};

constexpr uint16_t kHistoryMask = 0x3FF; // 10 answers

const char *const kWords[] = {
    "TEE",  "TIE",  "TEA",  "EAT",  "ATE",  "IT",   "AT",   "TEN",  "NET",  "TIN",  "ANT",  "NINE",
    "TEAM", "MEET", "MAN",  "TIME", "NAME", "SEA",  "SIT",  "SUN",  "MIST", "NEST", "USE",  "RAIN",
    "STAR", "TREE", "TRAM", "WATER", "WIND", "WEST", "DAY", "DESK", "RED",  "DARK", "MILK", "KING",
    "GAME", "DOG",  "GOOD", "MOON", "ROAD", "HOME", "HAT",  "SHIP", "FIVE", "OVEN", "FISH", "FOUR",
    "LAMP", "BLUE", "LEFT", "SHOP", "JAZZ", "BOX",  "BIKE", "CAKE", "CITY", "ZERO", "QUIZ", "JUMP"};

bool canSpell(const MethodProgress &p, const char *word) {
    const char *order = orderOf(Method::EasyFirst);
    for (const char *c = word; *c; c++)
        if (strchr(order, *c) - order >= p.unlocked) return false;
    return true;
}

} // namespace

const char *orderOf(Method m) { return kOrders[(int)m]; }

int listenWpm(Method m, int unlocked) {
    if (m == Method::BySound) return 20;
    const int wpm = 5 + (unlocked - kFirstLetters) / 2;
    return wpm < 20 ? wpm : 20;
}

int sendWpm(Method m, int unlocked) {
    const int wpm = listenWpm(m, unlocked);
    return wpm < 10 ? wpm : 10;
}

MethodProgress freshMethod() {
    MethodProgress p = {};
    p.unlocked = kFirstLetters;
    return p;
}

Progress freshProgress() {
    Progress p = {};
    p.version = kProgressVersion;
    p.pitch = kStartPitch;
    p.method = Method::BySound;
    for (MethodProgress &m : p.methods) m = freshMethod();
    return p;
}

bool validProgress(const Progress &p) {
    if (p.version != kProgressVersion) return false;
    if (p.pitch < kMinPitch || p.pitch > kMaxPitch) return false;
    if ((uint8_t)p.method >= kMethods) return false;
    for (const MethodProgress &m : p.methods)
        if (m.unlocked < kFirstLetters || m.unlocked > kLetters || m.introduced > m.unlocked) return false;
    return true;
}

void recordAnswer(MethodProgress &p, Mode mode, int index, bool right) {
    uint16_t &h = p.misses[(int)mode][index];
    h = (uint16_t)(((h << 1) | (right ? 0 : 1)) & kHistoryMask);
}

int letterWeight(const MethodProgress &p, Mode mode, int index) {
    int weight = index == p.unlocked - 1 ? 3 : 1;
    for (uint16_t h = p.misses[(int)mode][index] & kHistoryMask; h; h >>= 1) weight += h & 1;
    return weight;
}

int pickLetter(const MethodProgress &p, Mode mode, int last, int beforeLast, Random random) {
    const int barred = last == beforeLast ? last : -1;
    uint32_t total = 0;
    for (int i = 0; i < p.unlocked; i++)
        if (i != barred) total += (uint32_t)letterWeight(p, mode, i);
    uint32_t r = random(total);
    int pick = 0;
    for (int i = 0; i < p.unlocked; i++) {
        if (i == barred) continue;
        pick = i;
        const uint32_t w = (uint32_t)letterWeight(p, mode, i);
        if (r < w) break;
        r -= w;
    }
    return pick;
}

const char *pickWord(const MethodProgress &p, const char *last, Random random) {
    uint32_t n = 0;
    for (const char *w : kWords) n += canSpell(p, w);
    if (n < 3) return nullptr;
    if (last) n--; // `last` was picked from the same list
    uint32_t r = random(n);
    for (const char *w : kWords)
        if (canSpell(p, w) && w != last && r-- == 0) return w;
    return nullptr;
}

} // namespace morse
