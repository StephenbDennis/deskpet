// Loads animations from the SD card, falling back to the copy in the firmware.
//
// A .pet file is "HZP1", then a 2-byte version, width, height, frame count and
// colour count (one byte each), the 16-bit colours, and one byte per cell. Cell 0
// is transparent and cell n uses colour n. Numbers are little-endian.
//
// The pet writes any file that is missing and updates its own old versions. Files
// with version 0 are yours, and it never changes them.
#pragma once
#include <vector>

#include "../canvas.h"

class Animation {
 public:
  // Reads the sheet from the card, or uses the built-in copy. Does nothing if it is
  // loaded already.
  void load(const Sheet& builtIn, Canvas& canvas, bool useCard);
  const Picture& frame(int i) const { return frames_.empty() ? builtIn_->frames[i] : frames_[i]; }
  bool fromCard() const { return !frames_.empty(); }
  void unload();   // gives its memory back, until the next load

 private:
  const Sheet* builtIn_ = nullptr;
  bool askedCard_ = false;
  std::vector<uint8_t> cells_;
  std::vector<Picture> frames_;
};

// Puts a sheet on the card if it isn't there yet or an older version is.
bool installSheet(const Sheet& sheet, const uint16_t* palette, int colours, uint16_t version);
