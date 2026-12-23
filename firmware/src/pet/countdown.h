// One timer, shown as an hourglass that really runs down.
#pragma once
#include <stdint.h>

class Countdown {
 public:
  void start(uint32_t now, uint32_t length) {
    length_ = length;
    ends_ = now + length;
    set_ = true;
  }
  void add(uint32_t now, uint32_t more) {   // to a running timer, or one that just ended
    uint32_t left = this->left(now);
    if (left == 0) length_ = 0;
    ends_ = now + left + more;
    length_ += more;
  }
  void stop() { set_ = false; }

  bool set() const { return set_; }                                   // running, or waiting to be noticed
  bool rang(uint32_t now) const { return set_ && left(now) == 0; }
  uint32_t left(uint32_t now) const { return set_ && (int32_t)(ends_ - now) > 0 ? ends_ - now : 0; }
  uint32_t unanswered(uint32_t now) const { return rang(now) ? now - ends_ : 0; }   // since it ended
  int sand(uint32_t now) const {   // 0 when full to 3 when empty
    uint32_t left = this->left(now);
    return left == 0 ? 3 : (length_ - left) / (length_ / 3 + 1);
  }

 private:
  bool set_ = false;
  uint32_t ends_ = 0, length_ = 0;
};
