#include "light.h"

#include <math.h>

#include <algorithm>

namespace {
constexpr uint32_t MINUTE = 60000, DAY = 24 * 60 * MINUTE;
}

void RoomLight::recall(int brightest, int darkest) {
  if (brightest < 0 || darkest < brightest) return;
  brightest_ = brightest;
  darkest_ = darkest;
}

void RoomLight::learn(uint32_t now, int reading) {
  if (average_ < 0) {
    average_ = reading;
    last_ = now;
  }
  const uint32_t passed = std::min<uint32_t>(now - last_, 1000);   // after a page has covered the pet, one reading mustn't count for all of that time
  last_ = now;
  watched_ = std::min(watched_ + passed, MINUTE);
  if (watched_) average_ += (reading - average_) * passed / watched_;
  if (watched_ < MINUTE) return;       // it may still be in somebody's hands
  const int level = lroundf(average_);
  if (brightest_ < 0) brightest_ = darkest_ = level;
  if (!day_) day_ = now, low_ = high_ = level;
  brightest_ = std::min(brightest_, level);
  darkest_ = std::max(darkest_, level);
  low_ = std::min(low_, level);
  high_ = std::max(high_, level);
  if (now - day_ < DAY) return;
  // Rooms change, and a night in a closed box is darker than any room. So each day that had
  // both light and dark counts for half. One that didn't, such as in a holiday, says nothing.
  if (high_ - low_ >= CONTRAST) {
    brightest_ += (low_ - brightest_) / 2;
    darkest_ += (high_ - darkest_) / 2;
  }
  day_ = now;
  low_ = high_ = level;
}

int RoomLight::darkness(int reading) const {
  if (!known()) return -1;
  return std::max(0, std::min((reading - brightest_) * 100 / (darkest_ - brightest_), 100));
}
