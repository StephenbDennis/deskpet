#include "control.h"

#include "../board.h"

namespace pet {

Control control;

namespace {

int8_t part(float v) { return v > 127 ? 127 : v < -127 ? -127 : (int8_t)v; }

// Tries for a fifth of a second. Movement can be late, but a press must not go missing.
template <typename Send>
bool surely(Send send) {
  for (int i = 0; i < 20; i++) {
    if (send()) return true;
    if (!board::link().computer) return true;   // gone, and it let go by itself
    board::wait(10);
  }
  return false;
}

}  // namespace

bool Control::ready() const { return board::link().computer; }

void Control::begin() {
  active_ = true;
  left_ = false;
  dx_ = dy_ = 0;
  wheel_ = 0;
  board::quickLink(true);
}

void Control::stop() {
  if (!active_) return;
  active_ = left_ = false;
  if (!ready()) return;
  bool freed = surely([] { return board::mouse(0, 0, 0, false, false); });
  freed &= surely([] { return board::keyboard(0, 0); });
  freed &= surely([] { return board::mediaKey(0); });
  if (freed) return board::quickLink(false);
  board::log("the computer didn't answer, disconnecting it");   // so that no key stays down
  board::dropComputer();
}

void Control::move(float dx, float dy) {
  dx_ += dx;
  dy_ += dy;
}

void Control::scroll(int notches) { wheel_ += notches; }

void Control::flush() {
  if (!active_) return;
  int8_t x = part(dx_), y = part(dy_), w = part(wheel_);
  if (!x && !y && !w) return;
  if (!board::mouse(x, y, w, left_, false)) return;   // it goes with the next one
  dx_ -= x;
  dy_ -= y;
  wheel_ -= w;
}

bool Control::buttons(bool left, bool right) {
  return surely([=] { return board::mouse(0, 0, 0, left, right); });
}

void Control::holdLeft(bool down) {
  if (!active_ || down == left_) return;
  left_ = down;
  if (!buttons(down, false)) stop();
}

void Control::click(bool right) {
  if (!active_) return;
  if (!buttons(!right, right) || !buttons(false, false)) stop();
}

void Control::key(uint8_t modifiers, uint8_t code) {
  if (!active_) return;
  bool sent = surely([=] { return board::keyboard(modifiers, code); });
  if (!surely([] { return board::keyboard(0, 0); }) || !sent) stop();
}

void Control::media(uint16_t code) {
  if (!active_) return;
  bool sent = surely([=] { return board::mediaKey(code); });
  if (!surely([] { return board::mediaKey(0); }) || !sent) stop();
}

}  // namespace pet
