#include "animation.h"

#include <string.h>

#include "../board.h"

namespace {

constexpr char MAGIC[] = {'H', 'Z', 'P', '1'};
constexpr size_t HEADER = 10;

uint16_t word(const uint8_t* p) { return p[0] | p[1] << 8; }

struct FileInfo {
  uint16_t version;
  uint8_t w, h, frames, colours;
};

bool parse(const std::vector<uint8_t>& d, FileInfo& f) {
  if (d.size() < HEADER || memcmp(d.data(), MAGIC, 4) != 0) return false;
  f = {word(&d[4]), d[6], d[7], d[8], d[9]};
  return d.size() == HEADER + 2u * f.colours + (size_t)f.frames * f.w * f.h;
}

}  // namespace

void Animation::unload() {
  builtIn_ = nullptr;
  frames_.clear();
  std::vector<uint8_t>().swap(cells_);   // clearing alone would keep the memory
}

void Animation::load(const Sheet& builtIn, Canvas& canvas, bool useCard) {
  if (builtIn_ == &builtIn && askedCard_ == useCard) return;
  unload();   // first, so that there is never room needed for two
  builtIn_ = &builtIn;
  askedCard_ = useCard;
  if (!useCard) return;
  std::vector<uint8_t> file;
  if (!board::readFile(builtIn.path, file)) return;
  FileInfo f;
  const Picture& like = builtIn.frames[0];
  if (!parse(file, f) || f.w != like.w || f.h != like.h || f.frames != builtIn.count) {
    board::log("%s is not usable, using the built-in copy", builtIn.path);
    return;
  }
  uint8_t mapped[256] = {};
  for (int i = 0; i < f.colours; i++) mapped[i + 1] = canvas.colour(word(&file[HEADER + 2 * i]));
  const size_t start = HEADER + 2 * f.colours;
  cells_.swap(file);
  for (size_t i = start; i < cells_.size(); i++) cells_[i] = cells_[i] <= f.colours ? mapped[cells_[i]] : 0;
  for (int i = 0; i < f.frames; i++) frames_.push_back({f.w, f.h, &cells_[start + (size_t)i * f.w * f.h]});
}

bool installSheet(const Sheet& sheet, const uint16_t* palette, int colours, uint16_t version) {
  std::vector<uint8_t> file;
  if (board::readFile(sheet.path, file)) {
    FileInfo f;
    if (!parse(file, f) || f.version == 0 || f.version >= version) return true;
  }
  const Picture& like = sheet.frames[0];
  file.assign(MAGIC, MAGIC + 4);
  file.push_back(version & 0xFF);
  file.push_back(version >> 8);
  file.push_back(like.w);
  file.push_back(like.h);
  file.push_back(sheet.count);
  file.push_back(colours - 1);   // colour 0 is transparent and isn't stored
  for (int i = 1; i < colours; i++) {
    file.push_back(palette[i] & 0xFF);
    file.push_back(palette[i] >> 8);
  }
  for (int i = 0; i < sheet.count; i++) file.insert(file.end(), sheet.frames[i].cells, sheet.frames[i].cells + like.w * like.h);
  bool ok = board::writeFile(sheet.path, file);
  board::log("%s %s", ok ? "wrote" : "could not write", sheet.path);
  return ok;
}
