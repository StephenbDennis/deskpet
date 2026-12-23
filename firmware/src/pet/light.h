// Learns how bright and how dark its room gets. What the sensor reads depends on the lamps,
// the window and the opening in the case, so no single number is dark everywhere.
#pragma once
#include <stdint.h>

class RoomLight {
 public:
  static constexpr int CONTRAST = 600;     // between light and dark, or it hasn't seen both yet

  void recall(int brightest, int darkest);   // from before the power went, or -1
  void learn(uint32_t now, int reading);     // a few times a second; it rises as the room gets darker
  bool known() const { return darkest_ - brightest_ >= CONTRAST; }
  int darkness(int reading) const;           // 0 to 100, or -1 until it knows the room
  int brightest() const { return brightest_; }
  int darkest() const { return darkest_; }

 private:
  int brightest_ = -1, darkest_ = -1;
  int low_ = 0, high_ = 0;                   // today
  float average_ = -1;                       // over about a minute, so a hand or a flash teaches nothing
  uint32_t watched_ = 0, last_ = 0, day_ = 0;
};
