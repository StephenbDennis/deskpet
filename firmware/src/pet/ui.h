// Drawing and waiting, shared by everything that covers the pet.
#pragma once
#include "../board.h"
#include "pages.h"
#include "scene.h"

namespace pet {

constexpr int CARD_TOP = CARD_ROWS * 4;
constexpr int BUTTONS = 276;                 // where a pair of buttons sits
constexpr uint32_t CLOSES_AFTER = 20000;     // pages close themselves after this long without a touch

inline lgfx::LGFXBase& g() { return board::screen(); }

// Breaks text into lines that fit, and returns how many there are, or most + 1 if
// it needs more.
int wrap(const std::string& text, int width, std::string* lines, int most);
void button(int x, int y, int w, int h, const char* label);
void twoButtons(const char* left, const char* right);
void drawCard(const std::string& text, const char* above, const char* left, const char* right = "Done");   // below the pet
void tabs(const char* const* names, const int* ends, int count, int open);   // each reaches as far as its end
void line(const char* text, int y);          // small and centred
void words(const char* text, int x, int y, uint32_t colour);   // small; ^ is a degree sign
std::string named(const char* rest, const char* otherwise);   // a small line that starts with the name, if it fits
void title(const char* text);                // on an empty page, also with ^

// Waits for the next touch. Returns false when the page should close by itself.
class PageWait {
 public:
  explicit PageWait(uint32_t patience = CLOSES_AFTER) : used_(board::now()), patience_(patience) {}

  bool touch(board::Point& at, uint32_t giveUp = 0) {   // with giveUp, also returns after that long, with at.x = -1
    uint32_t start = board::now();
    for (;;) {
      board::wait(10);
      finger.poll();
      boot.poll();
      uint32_t now = board::now();
      if (finger.down) used_ = now;
      if (boot.pressed || now - used_ >= patience_ || board::link().passkey) return false;
      board::backlight(pageLight());
      if (finger.pressed) {
        at = finger.at;
        return true;
      }
      if (giveUp && now - start >= giveUp) {
        at = {-1, -1};
        return true;
      }
    }
  }

 private:
  uint32_t used_, patience_;
};

}  // namespace pet
