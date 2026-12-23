// Play time: for 10 minutes, the pet now and then tugs the cursor and then hides or turns
// the screen upside down. It only works out when and where to; the moves themselves go
// through Control. It never clicks and never types.
#pragma once
#include <math.h>
#include <stdint.h>

class PlayTime {
 public:
  static constexpr uint32_t LASTS = 10 * 60000u, TUG_MOST = 3000, CATCH_WITHIN = 10000;

  void start(uint32_t now) {
    on_ = true;
    tugging_ = loose_ = false;
    ends_ = now + LASTS;
    next_ = now + 5000;
    caught_ = 0;
    escaped_ = now;
  }
  void stop() { on_ = tugging_ = loose_ = false; }

  bool on() const { return on_; }
  uint32_t left(uint32_t now) const { return on_ && (int32_t)(ends_ - now) > 0 ? ends_ - now : 0; }
  int caught() const { return caught_; }
  bool tugging() const { return tugging_; }
  bool loose() const { return loose_; }                                     // tugged, and can still be caught
  bool hiding() const { return loose_ && !tugging_ && !upside_; }
  bool upsideDown() const { return loose_ && !tugging_ && upside_; }

  // Call on every pass. `free` is whether nothing else is going on: if it isn't, a tug
  // ends at once and the next one waits.
  void step(uint32_t now, bool free, uint32_t random) {
    if (!on_) return;
    if (left(now) == 0) return stop();
    if (tugging_ && (!free || done_)) tugging_ = false;
    if (loose_ && !tugging_ && now - began_ >= CATCH_WITHIN) {
      loose_ = false;
      escaped_ = now;
      next_ = now + 12000 + random % 25000;
    }
    if (loose_ || (int32_t)(now - next_) < 0) return;
    if (left(now) < TUG_MOST + 1000) return;   // no time to put the cursor back
    if (!free) {
      next_ = now + 3000;
      return;
    }
    tugging_ = loose_ = true;
    began_ = now;
    length_ = 1600 + random % (TUG_MOST - 1700);
    done_ = false;
    kind_ = random / 7 % 3;
    upside_ = random / 21 % 2;
    angle_ = random / 42 % 628 / 100.0f;
    x_ = y_ = 0;
  }

  // How far to move the cursor since the last call. Every tug ends about where it began.
  void pull(uint32_t now, float& dx, float& dy) {
    dx = dy = 0;
    if (!tugging_) return;
    constexpr float TURN = 6.2832f;
    float part = (float)(now - began_) / length_, x = 0, y = 0;
    if (part >= 1) {   // one last pull, back to exactly where it began
      part = 1;
      done_ = true;
    }
    if (kind_ == 0) {          // three yanks one way, and it slides back
      float far = part < 0.7f ? yanks(part / 0.7f) : 1 - smooth((part - 0.7f) / 0.3f);
      x = 260 * far * cosf(angle_);
      y = 260 * far * sinf(angle_);
    } else if (kind_ == 1) {   // twice round
      x = 95 * sinf(part * 2 * TURN);
      y = 95 * (1 - cosf(part * 2 * TURN));
    } else {                   // shakes it, less and less
      x = 130 * sinf(part * 4 * TURN) * (1 - part);
    }
    dx = x - x_;
    dy = y - y_;
    x_ = x;
    y_ = y;
  }

  // A tap on the pet. True if that caught it.
  bool grab(uint32_t now, uint32_t random) {
    if (!loose_) return false;
    tugging_ = loose_ = false;
    caught_++;
    next_ = now + 12000 + random % 25000;
    return true;
  }
  bool justEscaped(uint32_t now) const { return now - escaped_ < 1500; }   // a tap that came a moment too late

 private:
  static float smooth(float p) { return p <= 0 ? 0 : p >= 1 ? 1 : p * p * (3 - 2 * p); }
  static float yanks(float p) {
    float at = p * 3, whole = floorf(at);
    return (whole + smooth((at - whole) / 0.45f)) / 3;
  }

  bool on_ = false, tugging_ = false, loose_ = false, upside_ = false, done_ = false;
  uint32_t ends_ = 0, next_ = 0, began_ = 0, length_ = 1, escaped_ = 0;
  int kind_ = 0, caught_ = 0;
  float angle_ = 0, x_ = 0, y_ = 0;
};
