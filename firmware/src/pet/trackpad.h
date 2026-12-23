// Turns a finger on the glass into what a touchpad does. The right edge scrolls.
#pragma once
#include <math.h>
#include <stdlib.h>

#include "../input.h"

namespace pet {

class Trackpad {
 public:
  struct Moves {
    float dx, dy;           // of the cursor
    int notches;            // of the wheel; down is negative
    bool click;
    bool grab, drop;        // the left button goes down, or up again
  };

  explicit Trackpad(int scrollFrom) : scrollFrom_(scrollFrom) {}

  Moves follow(const Finger& f, uint32_t now) {
    Moves m = {0, 0, 0, false, false, false};
    if (f.pressed) {
      on_ = true;
      moved_ = false;
      scrolling_ = f.at.x >= scrollFrom_;
      start_ = last_ = f.at;
      began_ = lastAt_ = now;
      speed_ = 0;
      if (!scrolling_ && tapped_ && now - tappedAt_ < AGAIN) m.grab = holding_ = true;   // tap, then slide, drags
      tapped_ = false;
      return m;
    }
    if (!on_) return m;
    if (f.released) {
      on_ = false;
      if (holding_) {
        holding_ = false;
        m.drop = true;
      } else if (!moved_ && !scrolling_ && now - began_ < TAP) {
        m.click = tapped_ = true;
        tappedAt_ = now;
      }
      return m;
    }
    int x = f.at.x - last_.x, y = f.at.y - last_.y;
    if (!moved_) {   // a resting finger wobbles
      int far = abs(f.at.x - start_.x) + abs(f.at.y - start_.y);
      if (far < WOBBLE) return m;
      moved_ = true;
      last_ = f.at;   // starts from here, without a jump
      lastAt_ = now;
      return m;
    }
    if (scrolling_) {
      int notches = y / NOTCH;
      m.notches = -notches;
      last_.y += notches * NOTCH;
      return m;
    }
    if (!x && !y) return m;
    float seconds = (now - lastAt_) / 1000.0f;
    if (seconds > 0) speed_ += (sqrtf(x * x + y * y) / seconds - speed_) * 0.4f;
    float gain = SLOWEST + (speed_ - 40) / 700 * (FASTEST - SLOWEST);   // careful when slow, far when fast
    gain = gain < SLOWEST ? SLOWEST : gain > FASTEST ? FASTEST : gain;
    m.dx = x * gain;
    m.dy = y * gain;
    last_ = f.at;
    lastAt_ = now;
    return m;
  }

  void reset() { on_ = tapped_ = holding_ = false; }

 private:
  static constexpr uint32_t TAP = 250, AGAIN = 350;   // milliseconds
  static constexpr int WOBBLE = 6, NOTCH = 14;        // pixels
  static constexpr float SLOWEST = 1, FASTEST = 4;
  int scrollFrom_;
  bool on_ = false, moved_ = false, scrolling_ = false, tapped_ = false, holding_ = false;
  board::Point start_ = {0, 0}, last_ = {0, 0};
  uint32_t began_ = 0, lastAt_ = 0, tappedAt_ = 0;
  float speed_ = 0;
};

}  // namespace pet
