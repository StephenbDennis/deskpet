// A drawing of 40 x 40 cells in 8 colours. It travels, and is kept, as text: one
// character for every two cells.
#pragma once
#include <stdint.h>
#include <string.h>

#include <string>

struct Doodle {
  static constexpr int SIZE = 40, COLOURS = 8;   // colour 0 is bare paper
  static constexpr size_t LENGTH = SIZE * SIZE / 2;
  uint8_t cells[SIZE][SIZE] = {};

  static const char* letters() { return "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_"; }

  static bool valid(const std::string& text) {
    if (text.size() != LENGTH) return false;
    for (char c : text)
      if (!c || !strchr(letters(), c)) return false;
    return true;
  }

  static uint8_t cell(const std::string& text, int x, int y) {   // straight from valid text, which saves memory
    int two = strchr(letters(), text[(y * SIZE + x) / 2]) - letters();
    return x % 2 ? two & 7 : two >> 3;
  }

  bool read(const std::string& text) {   // false, and no change, if it isn't a drawing
    if (!valid(text)) return false;
    for (int y = 0; y < SIZE; y++)
      for (int x = 0; x < SIZE; x++) cells[y][x] = cell(text, x, y);
    return true;
  }

  std::string write() const {
    std::string text(LENGTH, '0');
    for (size_t i = 0; i < LENGTH; i++) text[i] = letters()[cells[i * 2 / SIZE][i * 2 % SIZE] << 3 | cells[i * 2 / SIZE][i * 2 % SIZE + 1]];
    return text;
  }

  bool blank() const {
    for (int y = 0; y < SIZE; y++)
      for (int x = 0; x < SIZE; x++)
        if (cells[y][x]) return false;
    return true;
  }

  // Every cell between two points, so that a quick finger leaves a line and not dots.
  void line(int x, int y, int x2, int y2, uint8_t colour) {
    int dx = x2 > x ? x2 - x : x - x2, dy = y2 > y ? y2 - y : y - y2, gap = dx - dy;
    for (;;) {
      if (x >= 0 && x < SIZE && y >= 0 && y < SIZE) cells[y][x] = colour;
      if (x == x2 && y == y2) return;
      int twice = 2 * gap;
      if (twice > -dy) gap -= dy, x += x2 > x ? 1 : -1;
      if (twice < dx) gap += dx, y += y2 > y ? 1 : -1;
    }
  }
};
