#include "doodles.h"

#include <vector>

#include "../board.h"
#include "dreams.h"
#include "ui.h"

namespace pet {
namespace {

constexpr uint32_t RGB[Doodle::COLOURS] = {0xFDF3E3, 0x3A261C, 0xE2506F, 0xF0A63C, 0xFFD45E, 0x62B35C, 0x5A8FD6, 0x7A5CC0};
constexpr int CELL = 6, SWATCHES = 246, SWATCH = 30;   // pixels
constexpr uint32_t PATIENCE = 2 * MINUTE;

std::vector<std::string> waiting;
std::string onWall;                               // the last one opened
Doodle pad;                                       // half drawn, for as long as the pet is on

uint16_t rgb565(uint32_t c) { return (c >> 19 & 0x1F) << 11 | (c >> 10 & 0x3F) << 5 | (c >> 3 & 0x1F); }

const char* const KEYS[MOST_LETTERS] = {"letter1", "letter2", "letter3"};   // one each, as the chip can't always fit long text

void save() {
  for (int i = 0; i < MOST_LETTERS; i++) {
    std::string text = i < letters() ? waiting[i] : "";
    if (board::loadText(KEYS[i]) != text) board::saveText(KEYS[i], text);
  }
}

template <class At>
void drawCells(At at, int y0 = 0, int y1 = Doodle::SIZE) {
  for (int y = y0; y < y1; y++) {
    int start = 0, c = at(0, y);
    for (int x = 1; x <= Doodle::SIZE; x++) {
      int next = x < Doodle::SIZE ? at(x, y) : -1;
      if (next == c) continue;
      g().fillRect(start * CELL, y * CELL, (x - start) * CELL, CELL, RGB[c]);   // a run of one colour
      start = x, c = next;
    }
  }
}

int padAt(int x, int y) { return pad.cells[y][x]; }
int wallAt(int x, int y) { return Doodle::cell(onWall, x, y); }

void note(const char* text) {
  g().fillRect(0, 242, 240, 78, PAPER);
  line(text, 260);
}

void drawSwatches(int chosen) {
  for (int i = 0; i < Doodle::COLOURS; i++) {
    int c = (i + 1) % Doodle::COLOURS, x = i * SWATCH;   // the paper, which rubs out, comes last
    g().fillRect(x, SWATCHES, SWATCH, 28, PAPER);
    if (c == chosen) g().fillRoundRect(x + 1, SWATCHES, 28, 28, 6, INK);
    g().fillRoundRect(x + 4, SWATCHES + 3, 22, 22, 4, RGB[c]);
    if (!c) g().drawRoundRect(x + 4, SWATCHES + 3, 22, 22, 4, SOFT);
  }
}

void drawPad(int chosen) {
  g().fillScreen(PAPER);
  drawCells(padAt);
  g().fillRect(0, 240, 240, 2, INK);
  drawSwatches(chosen);
  button(6, 282, 72, 34, "Clear");
  button(84, 282, 72, 34, "Close");
  button(162, 282, 72, 34, "Send");
}

}  // namespace

void loadDoodles() {
  for (const char* key : KEYS) {
    std::string text = board::loadText(key);
    if (Doodle::valid(text)) waiting.push_back(text);
  }
  onWall = board::loadText("picture");
  if (!Doodle::valid(onWall)) onWall.clear();
}

int letters() { return waiting.size(); }

bool holdsLetter() {
  return !waiting.empty() && (cheerful() || mood.mood() == Mood::Daydreaming) && !card && !performing() && !elsewhere();
}

const char* receiveDoodle(const std::string& text) {
  if (!Doodle::valid(text)) return "That drawing didn't arrive in one piece. Try again.";
  if (waiting.size() >= MOST_LETTERS) return "3 doodles are still waiting to be opened. Try again later.";
  waiting.push_back(text);
  save();
  tellPages = true;
  board::log("a doodle came, %d waiting", letters());
  if (!isAsleep() && !isQuiet(world) && !focusing() && !elsewhere()) mood.welcome(board::now());
  return nullptr;
}

void tellDoodle() {
  std::string mine = board::loadText("doodle");
  if (mine.size() == Doodle::LENGTH) board::send("{\"doodle\":\"" + mine + "\"}");
}

bool hasPicture() { return !onWall.empty(); }

void drawPicture() {   // at half size: whichever colour is on top in each 2 x 2 cells
  static std::string drawn;
  static uint8_t small[20][20];
  if (drawn != onWall) {
    drawn = onWall;
    for (int y = 0; y < 20; y++)
      for (int x = 0; x < 20; x++) {
        int c = 0;
        for (int i = 0; i < 4 && !c; i++) c = wallAt(x * 2 + i % 2, y * 2 + i / 2);
        small[y][x] = c;
      }
  }
  const uint8_t frame = canvas.colour(rgb565(0x8F5634)), edge = canvas.colour(rgb565(INK));
  for (int y = -2; y < 22; y++)
    for (int x = -2; x < 22; x++) {
      bool inside = x >= 0 && y >= 0 && x < 20 && y < 20, rim = x == -2 || y == -2 || x == 21 || y == 21;
      canvas.cell(FRAME_AREA.x + 2 + x, FRAME_AREA.y + 2 + y, inside ? canvas.colour(rgb565(RGB[small[y][x]])) : rim ? edge : frame);
    }
}

void showLetter() {
  for (;;) {
    if (!waiting.empty()) {
      onWall = waiting.front();
      waiting.erase(waiting.begin());
      save();
      board::saveText("picture", onWall);
      board::log("a doodle comes out, %d left", letters());
      mood.praise(board::now());
      remember(Dream::Letter);
      tellPages = true;
      answerPages();   // the sender may be watching
    }
    if (onWall.empty()) return;
    g().fillScreen(PAPER);
    drawCells(wallAt);
    g().fillRect(0, 240, 240, 2, INK);
    bool more = !waiting.empty();
    line(more ? "There is another one" : "From the web page", 257);
    twoButtons("Draw one", more ? "Next" : "Close");
    PageWait page(MINUTE);
    board::Point p;
    do {
      if (!page.touch(p)) return;
    } while (p.y < BUTTONS - 6);
    if (p.x < 120) return showPad();
    if (!more) return;
  }
}

void showPad() {
  static int colour = 1;
  drawPad(colour);
  uint32_t used = board::now();
  int lastX = -1, lastY = -1;
  for (;;) {
    board::wait(10);
    finger.poll();
    boot.poll();
    const uint32_t now = board::now();
    world.now = now;
    answerPages();
    if (finger.down) used = now;
    bool resting = !finger.down && now - used >= 1500;
    if (boot.pressed || board::link().passkey || now - used >= PATIENCE || (resting && cardWaiting())) return;
    board::backlight(pageLight());
    if (!finger.down) {
      lastX = -1;
      continue;
    }
    if (finger.at.y < 240 && (finger.pressed || lastX >= 0)) {
      int x = finger.at.x / CELL, y = finger.at.y / CELL;
      if (x == lastX && y == lastY) continue;
      if (lastX < 0) lastX = x, lastY = y;
      int wide = colour ? 0 : 1;   // the rubber is wider
      for (int j = -wide; j <= wide; j++)
        for (int i = -wide; i <= wide; i++) pad.line(lastX + i, lastY + j, x + i, y + j, colour);
      int top = (y < lastY ? y : lastY) - wide, bottom = (y > lastY ? y : lastY) + wide + 1;
      drawCells(padAt, top < 0 ? 0 : top, bottom > Doodle::SIZE ? Doodle::SIZE : bottom);
      lastX = x, lastY = y;
    } else if (!finger.pressed) {
      lastX = -1;   // slid off the paper
    } else if (finger.at.y < 278) {
      colour = (finger.at.x / SWATCH + 1) % Doodle::COLOURS;
      drawSwatches(colour);
    } else if (finger.at.x < 80) {
      pad = Doodle();
      drawPad(colour);
    } else if (finger.at.x < 160) {
      return;
    } else if (!pad.blank()) {
      board::saveText("doodle", pad.write());
      tellDoodle();
      pad = Doodle();
      board::log("doodle sent");
      note("It's on its way to the web page.");
      mood.praise(now);
      remember(Dream::Letter);
      kind(1);
      board::Point p;
      PageWait().touch(p, 1500);
      return;
    }
  }
}

}  // namespace pet
