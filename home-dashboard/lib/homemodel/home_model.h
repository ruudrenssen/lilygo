// Plain data model for the home dashboard, plus the code that fills it from
// the JSON the data sources send. No Arduino or display code in here, so it
// can be unit tested on the host (pio test -e native).
#pragma once

#include <ArduinoJson.h>
#include <stddef.h>
#include <stdint.h>

namespace home {

// ---------------------------------------------------------------- dates

struct Ymd {
    int y = 1970, m = 1, d = 1;
};

int32_t daysFromCivil(Ymd);       // days since 1970-01-01
Ymd civilFromDays(int32_t days);
int weekday(Ymd);                 // 0 = Maandag ... 6 = Zondag
bool parseYmd(const char *s, Ymd &out); // "YYYY-MM-DD"
inline bool sameDay(Ymd a, Ymd b) { return a.y == b.y && a.m == b.m && a.d == b.d; }

// "Vandaag", "Morgen", the weekday for 2..6 days ahead, else "Woensdag 23 dec".
void dayHeading(Ymd day, Ymd today, char *buf, size_t len);
void shortDate(Ymd, char *buf, size_t len);  // "12 dec"
const char *weekdayName(int wd);             // "Maandag"
// "€ 0,25" (UTF-8), "-€ 0,03" for negative prices.
void formatEuro(float euro, char *buf, size_t len);
// "YYYY-MM-DDTHH:MM[:SS](+HH:MM|-HH:MM|Z)" to seconds since the epoch (UTC).
bool parseIsoUtc(const char *s, int64_t &epochUtc);

} // namespace home
