// Turns raw touch and button readings into presses and releases.
#pragma once
#include "board.h"

struct Finger {
  bool down = false, pressed = false, released = false;
  board::Point at = {0, 0};
  int misses = 0;

  void poll() {
    board::Point p;
    pressed = released = false;
    if (board::touch(p)) {
      misses = 0;
      at = p;
      pressed = !down;
      down = true;
    } else if (down && ++misses >= 3) {   // the chip drops single readings
      down = false;
      released = true;
    }
  }
};

struct BootButton {
  bool down = false, pressed = false;

  void poll() {
    bool d = board::bootPressed();
    pressed = d && !down;
    down = d;
  }
};
