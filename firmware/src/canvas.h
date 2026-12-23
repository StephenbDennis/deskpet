// The pet's picture: 60 x 80 cells of one byte each, shown at 4 x 4 pixels per
// cell. It takes 4.8 KB, where a full-size 16-bit picture would take 150 KB.
#pragma once
#include <LovyanGFX.hpp>
#include <stdint.h>
#include <string.h>

struct Picture {
  uint8_t w, h;
  const uint8_t* cells;   // palette index per cell; 0 is transparent
};

struct Sheet {            // the frames of one animation, built into the firmware
  const char* path;       // where the card keeps its copy
  uint8_t count;
  const Picture* frames;
};

class Canvas {
 public:
  static constexpr int W = 60, H = 80, SCALE = 4;

  template <size_t N>
  void setPalette(const uint16_t (&colours)[N]) {
    static_assert(N <= 256, "a cell holds one byte");
    for (size_t i = 0; i < N; i++) palette_[i] = lgfx::getSwap16(colours[i]);
    colours_ = N;
  }

  // The palette index of a 16-bit colour, adding it if there is room.
  uint8_t colour(uint16_t rgb565) {
    uint16_t c = lgfx::getSwap16(rgb565);
    for (int i = 1; i < colours_; i++)
      if (palette_[i] == c) return i;
    if (colours_ == 256) return 1;
    palette_[colours_] = c;
    return colours_++;
  }

  void cell(int x, int y, uint8_t c) {
    if (x >= 0 && x < W && y >= 0 && y < H) cells_[y][x] = c;
  }

  uint8_t at(int x, int y) const { return x >= 0 && x < W && y >= 0 && y < H ? cells_[y][x] : 0; }

  void draw(const Picture& p, int x, int y) {
    for (int j = 0; j < p.h; j++) {
      if (y + j < 0 || y + j >= H) continue;
      for (int i = 0; i < p.w; i++) {
        uint8_t c = p.cells[j * p.w + i];
        if (c && x + i >= 0 && x + i < W) cells_[y + j][x + i] = c;
      }
    }
  }

  void drawDouble(const Picture& p, int x, int y) {   // twice the size
    for (int j = 0; j < p.h * 2; j++)
      for (int i = 0; i < p.w * 2; i++)
        if (uint8_t c = p.cells[j / 2 * p.w + i / 2]) cell(x + i, y + j, c);
  }

  void turnOver() {   // upside down
    for (int y = 0; y < H / 2; y++)
      for (int x = 0; x < W; x++) {
        uint8_t c = cells_[y][x];
        cells_[y][x] = cells_[H - 1 - y][W - 1 - x];
        cells_[H - 1 - y][W - 1 - x] = c;
      }
  }

  // Sends only the cells that changed since last time, or everything if `all`.
  // Only the top `rows` rows are touched. Returns how many pixels were sent.
  int show(lgfx::LGFXBase& g, bool all = false, int rows = H) {
    int sent = 0;
    g.startWrite();
    for (int y = 0; y < rows; y++) {
      int first = 0, last = W - 1;
      if (!all) {
        while (first < W && cells_[y][first] == shown_[y][first]) first++;
        if (first == W) continue;
        while (cells_[y][last] == shown_[y][last]) last--;
      }
      int w = (last - first + 1) * SCALE;
      for (int x = 0; x < w; x++) line_[x] = palette_[cells_[y][first + x / SCALE]];
      for (int k = 1; k < SCALE; k++) memcpy(line_ + k * w, line_, w * sizeof(line_[0]));
      g.pushImage(first * SCALE, y * SCALE, w, SCALE, reinterpret_cast<const lgfx::swap565_t*>(line_));
      sent += w * SCALE;
    }
    g.endWrite();
    memcpy(shown_, cells_, rows * W);
    return sent;
  }

 private:
  uint8_t cells_[H][W] = {};
  uint8_t shown_[H][W] = {};
  uint16_t palette_[256] = {};
  int colours_ = 1;
  uint16_t line_[W * SCALE * SCALE];
};
