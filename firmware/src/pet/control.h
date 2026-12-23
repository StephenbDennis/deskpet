// The only way the pet reaches the computer's mouse and keys. Pages use it while a finger
// is on the glass, and stop() lets go of everything at once.
#pragma once
#include <stdint.h>

namespace pet {

class Control {
 public:
  bool ready() const;                     // a computer is connected
  bool active() const { return active_; }

  void begin();                           // a page that controls the computer opened
  void stop();                            // and closed, or someone pressed BOOT

  void move(float dx, float dy);          // these gather up until flush()
  void scroll(int notches);
  void flush();
  void holdLeft(bool down);
  void click(bool right = false);
  void key(uint8_t modifiers, uint8_t code);   // pressed and let go
  void media(uint16_t code);

 private:
  bool buttons(bool left, bool right);
  bool active_ = false, left_ = false;
  float dx_ = 0, dy_ = 0;
  int wheel_ = 0;
};
extern Control control;

}  // namespace pet
