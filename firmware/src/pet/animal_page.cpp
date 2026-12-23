// Which animal the pet is: asked once, and changed from the settings.
#include "scene.h"
#include "sounds.h"
#include "ui.h"

namespace pet {
namespace {

constexpr int TOP = 42, ROW = 86, TALL = 82;
constexpr uint32_t TILE = 0xF8E4C6, RING = 0xF0A63C;

void drawTile(Animal a, bool chosen) {
  static const char* const LABELS[ANIMALS] = {"Owl", "Fox", "Dragon"};
  int y = TOP + (int)a * ROW;
  g().fillRoundRect(8, y, 224, TALL, 10, chosen ? RING : TILE);
  if (chosen) g().fillRoundRect(11, y + 3, 218, TALL - 6, 8, TILE);
  drawPortrait(a, 24, y + 1);
  g().setFont(&fonts::DejaVu18);
  g().setTextDatum(textdatum_t::middle_left);
  g().setTextColor(INK);
  g().drawString(LABELS[(int)a], 124, y + TALL / 2);
}

}  // namespace

bool chooseAnimal(bool first) {
  title(first ? "Who shall I be?" : "Which pet?");
  for (int i = 0; i < ANIMALS; i++) drawTile((Animal)i, !first && (Animal)i == animal);
  line(first ? "You can change it in Settings." : "Everything else stays the same.", 309);
  PageWait wait(first ? 2 * MINUTE : CLOSES_AFTER);
  const Animal before = animal;
  for (board::Point at; wait.touch(at, 100);) {
    answerPages();
    if (animal != before || (first && animalChosen)) return true;   // somebody chose on the web page
    int row = at.y < TOP ? -1 : (at.y - TOP) / ROW;
    if (row < 0 || row >= ANIMALS) continue;
    drawTile((Animal)row, true);
    if ((Animal)row != before) announce(Sound::Poof);
    become((Animal)row);
    return true;
  }
  return false;
}

}  // namespace pet
