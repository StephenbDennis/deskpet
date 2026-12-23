// Which animal, or fairy, the pet is: asked once, and changed from the settings.
#include "scene.h"
#include "sounds.h"
#include "ui.h"

namespace pet {
namespace {

constexpr int LEFT = 8, TOP = 42, WIDE = 110, TALL = 128, GAP = 4;   // two by two
constexpr uint32_t TILE = 0xF8E4C6, RING = 0xF0A63C;

void drawTile(Animal a, bool chosen) {
  static const char* const LABELS[ANIMALS] = {"Owl", "Fox", "Dragon", "Fairy"};
  const int x = LEFT + (int)a % 2 * (WIDE + GAP), y = TOP + (int)a / 2 * (TALL + GAP);
  g().fillRoundRect(x, y, WIDE, TALL, 10, chosen ? RING : TILE);
  if (chosen) g().fillRoundRect(x + 3, y + 3, WIDE - 6, TALL - 6, 8, TILE);
  drawPortrait(a, x + (WIDE - 80) / 2, y + 12);
  g().setFont(&fonts::DejaVu18);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(INK);
  g().drawString(LABELS[(int)a], x + WIDE / 2, y + 108);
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
    const int row = at.y < TOP ? -1 : (at.y - TOP) / (TALL + GAP), picked = row * 2 + (at.x >= 120);
    if (row < 0 || picked >= ANIMALS) continue;
    drawTile((Animal)picked, true);
    if ((Animal)picked != before) announce(Sound::Poof);
    become((Animal)picked);
    return true;
  }
  return false;
}

}  // namespace pet
