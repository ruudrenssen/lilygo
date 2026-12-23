#include "store.h"

#include <Arduino.h>
#include <Preferences.h>

namespace store {

namespace {
constexpr char kSpace[] = "morse", kKey[] = "progress";
}

morse::Progress load() {
    Preferences prefs;
    morse::Progress p = {};
    bool ok = false;
    if (prefs.begin(kSpace, true)) {
        ok = prefs.getBytesLength(kKey) == sizeof p && prefs.getBytes(kKey, &p, sizeof p) == sizeof p;
        prefs.end();
    }
    if (ok && morse::validProgress(p)) return p;
    Serial.println("[store] no usable progress, starting fresh");
    return morse::freshProgress();
}

void save(const morse::Progress &p) {
    Preferences prefs;
    if (!prefs.begin(kSpace, false) || prefs.putBytes(kKey, &p, sizeof p) != sizeof p)
        Serial.println("[store] saving failed");
    prefs.end();
}

} // namespace store
