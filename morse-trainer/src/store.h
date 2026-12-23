// Keeps the progress in the board's flash memory.
#pragma once

#include "lesson.h"

namespace store {

// Starts fresh when nothing usable is saved.
morse::Progress load();
void save(const morse::Progress &);

} // namespace store
