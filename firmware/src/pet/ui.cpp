#include "ui.h"

namespace pet {

int wrap(const std::string& text, int width, std::string* lines, int most) {
  int count = 0;
  std::string line;
  size_t at = 0;
  while (at < text.size()) {
    size_t space = text.find(' ', at);
    std::string word = text.substr(at, space == std::string::npos ? space : space - at);
    at = space == std::string::npos ? text.size() : space + 1;
    while (!word.empty()) {
      std::string longer = line.empty() ? word : line + " " + word;
      if (g().textWidth(longer.c_str()) <= width) {
        line = longer;
        break;
      }
      if (line.empty()) {   // one word wider than the card: cut it
        size_t n = word.size();
        while (n > 1 && g().textWidth(word.substr(0, n).c_str()) > width) n--;
        line = word.substr(0, n);
        word.erase(0, n);
      }
      if (count == most) return most + 1;
      lines[count++] = line;
      line.clear();
    }
  }
  if (line.empty()) return count;
  if (count == most) return most + 1;
  lines[count++] = line;
  return count;
}

void button(int x, int y, int w, int h, const char* label) {
  g().fillRoundRect(x, y, w, h, 7, BUTTON);
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(INK);
  g().drawString(label, x + w / 2, y + h / 2);
}

void twoButtons(const char* left, const char* right) {
  button(8, BUTTONS, 108, 36, left);
  button(124, BUTTONS, 108, 36, right);
}

void drawCard(const std::string& text, const char* above, const char* left, const char* right) {
  g().fillRect(0, CARD_TOP, 240, 320 - CARD_TOP, PAPER);
  g().fillRect(0, CARD_TOP, 240, 4, INK);
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::top_center);
  g().setTextColor(SOFT);
  g().drawString(above, 120, CARD_TOP + 9);
  std::string lines[3];
  g().setFont(&fonts::DejaVu18);
  int height = 22, count = wrap(text, 220, lines, 2);
  if (count > 2) {
    g().setFont(&fonts::DejaVu12);
    height = 16;
    count = wrap(text, 224, lines, 3);
    if (count > 3) count = 3;
  }
  g().setTextColor(INK);
  for (int i = 0; i < count; i++) g().drawString(lines[i].c_str(), 120, CARD_TOP + 28 + (48 - count * height) / 2 + i * height);
  twoButtons(left, right);
}

std::string named(const char* rest, const char* otherwise) {
  std::string text = petName() + rest;
  g().setFont(&fonts::DejaVu12);
  return g().textWidth(text.c_str()) <= 228 ? text : otherwise;
}

void line(const char* text, int y) {
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(SOFT);
  g().drawString(text, 120, y);
}

namespace {
void write(const char* text, int x, int y, uint32_t colour, int ringSize) {
  g().setTextDatum(textdatum_t::top_left);
  g().setTextColor(colour);
  std::string rest = text;
  for (size_t ring; (ring = rest.find('^')) != std::string::npos; rest = rest.substr(ring + 1)) {   // the font has none
    std::string part = rest.substr(0, ring);
    g().drawString(part.c_str(), x, y);
    x += g().textWidth(part.c_str()) + ringSize + 1;
    g().drawCircle(x, y + ringSize, ringSize, colour);
    x += ringSize + 2;
  }
  g().drawString(rest.c_str(), x, y);
}
}  // namespace

void words(const char* text, int x, int y, uint32_t colour) {
  g().setFont(&fonts::DejaVu12);
  write(text, x, y, colour, 2);
}

void tabs(const char* const* names, const int* ends, int count, int open) {
  constexpr uint32_t REST = 0xE3CFB0;
  g().fillRect(0, 36, 240, 2, REST);
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::middle_center);
  for (int i = 0; i < count; i++) {
    int x = i ? ends[i - 1] : 0, w = ends[i] - x;
    if (i == open) g().fillRect(x, 36, w, 2, INK);
    else g().fillRect(x, 0, w - 1, 36, REST);
    g().setTextColor(i == open ? INK : SOFT);
    g().drawString(names[i], x + w / 2, 18);
  }
}

void title(const char* text) {
  g().fillScreen(PAPER);
  g().setFont(&fonts::DejaVu18);
  write(text, 14, 12, INK, 3);
}

}  // namespace pet
