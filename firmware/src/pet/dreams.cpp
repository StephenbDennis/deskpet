#include "dreams.h"

#include "../board.h"
#include "../deskpet_art.h"
#include "scene.h"

namespace pet {
namespace {

constexpr uint32_t DREAM_SHOWS = 7000, MADE_SHOWS = 9000, PUFF = 700;

struct Thing {
  const char* name;
  const Picture* picture;
};
const Thing THINGS[DREAMS] = {
    {"a ball", &prop_ball}, {"a cookie", &prop_cookie}, {"hearts", &eyes_heart}, {"a paper plane", &prop_plane},
    {"a star ball", &prop_starball}, {"a letter", &prop_letter}, {"a box", &prop_box}, {"scissors", &hand_scissors},
    {"a trophy", &prop_trophy}, {"an hourglass", &hourglass_1}, {"music", &symbol_note},
};
constexpr unsigned ANY_NIGHT = 1u << (int)Dream::Ball | 1u << (int)Dream::Cookie | 1u << (int)Dream::Music;   // after a quiet day

unsigned happened = 0;            // one bit for each dream
int dream = -1;
uint32_t dreamSince = 0;

enum Made { DRAWING, TOWER, CRANE, FORT, MADE };
int made = -1;
uint32_t madeSince = 0;

}  // namespace

void remember(Dream d) { happened |= 1u << (int)d; }

void peekAtDream(uint32_t now) {
  if (dreamSince && now - dreamSince < DREAM_SHOWS) return;
  unsigned from = happened ? happened : ANY_NIGHT;
  if (dream >= 0 && (from & ~(1u << dream))) from &= ~(1u << dream);   // not the same twice in a row
  int next;
  do next = randomBelow(DREAMS);
  while (!(from >> next & 1));
  dream = next;
  dreamSince = now | 1;
  board::log("dreams of %s", THINGS[dream].name);
}

void followDreams() {
  static bool night = false;
  bool still = mood.phase() == Phase::Night;
  if (night && !still) happened = 0;   // a new day
  night = still;
}

void drawDream() {
  uint32_t t = world.now - dreamSince;
  if (!dreamSince || t >= DREAM_SHOWS) return;
  const Picture& p = *THINGS[dream].picture;
  canvas.draw(prop_dream, 2, 2);
  int up = t % 2400 >= 1200;
  if (p.w >= 8) return canvas.draw(p, 16 - p.w / 2, 12 - p.h / 2 - up);
  canvas.draw(p, 7, 10 - up);   // the small ones come in threes
  canvas.draw(p, 14, 6 + up);
  canvas.draw(p, 21, 10 - up);
}

void showMade(uint32_t now) {
  int next;
  do next = randomBelow(room == Room::Living ? MADE : FORT);   // the fort only fits there
  while (next == made);
  made = next;
  madeSince = now | 1;
  if (made == FORT) placePet(10);
  mood.praise(now);
  static const char* const NAMES[MADE] = {"a drawing", "a tower", "a paper crane", "a blanket fort"};
  board::log("made %s", NAMES[made]);
}

bool showsMade() { return madeSince && !card && mood.mood() == Mood::Happy && world.now - madeSince < MADE_SHOWS; }

void drawMade(int x, int floor, bool behind) {
  if (made == FORT) {
    canvas.draw(behind ? fort_back : fort_front, x - 9, floor - 7);
    uint32_t t = world.now - madeSince;
    if (!behind && t < PUFF) canvas.draw(prop_smoke, x + 2, floor + 6 - (int)t / 200);
    return;
  }
  if (behind) return;
  const Picture& p = made == DRAWING ? made_drawing : made == TOWER ? made_tower : made_crane;
  canvas.draw(p, x + 20 - p.w / 2, floor + (made == TOWER ? 21 : 22));
}

}  // namespace pet
