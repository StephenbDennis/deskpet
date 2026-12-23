// Decides when the pet holds up a sign: after 3 hours at the computer, and once a night if
// the computer is still in use past bedtime. All it knows is whether the computer is
// connected. It only sees the time, so it can be tested without a screen.
#pragma once
#include <stdint.h>

enum class Sign : uint8_t { None, Break, Bedtime };

class Signs {
 public:
  static constexpr uint32_t SITTING = 3 * 3600000u, A_BREAK = 5 * 60000u, PAST_BEDTIME = 15 * 60000u;

  // Call regularly. `free` is whether this is a good moment; if not, the sign waits.
  Sign follow(uint32_t now, bool computer, bool quiet, bool free) {
    if (computer != here_) {
      here_ = computer;
      if (!computer) left_ = now;
      else if (!seen_ || now - left_ >= A_BREAK) since_ = now;
      seen_ = true;
    }
    if (quiet != quiet_) {
      quiet_ = quiet;
      quietSince_ = now;
      told_ = false;
    }
    if (!here_) return Sign::None;
    if (quiet_) {
      since_ = now;   // a computer left on overnight isn't someone sitting there
      if (told_ || !free || now - quietSince_ < PAST_BEDTIME) return Sign::None;
      told_ = true;
      return Sign::Bedtime;
    }
    if (!free || now - since_ < SITTING) return Sign::None;
    since_ = now;
    return Sign::Break;
  }

  void rested(uint32_t now) { since_ = now; }

 private:
  bool here_ = false, seen_ = false, quiet_ = false, told_ = false;
  uint32_t since_ = 0, left_ = 0, quietSince_ = 0;
};
