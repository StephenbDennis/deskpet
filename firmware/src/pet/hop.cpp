#include "hop.h"

#include "../board.h"
#include "../deskpet_art.h"
#include "helper.h"
#include "sounds.h"

namespace pet {
namespace {

constexpr uint32_t SILENCE = 150000;   // without word from the page, the window must be gone

bool invited = false, out = false;
uint32_t heard = 0, patted = 0;

int signY(Room r) { return r == Room::Desk ? 34 : 49; }

}  // namespace

bool away() { return out; }
int hopState() { return out ? 1 : invited ? 2 : 0; }

void hopOver(uint32_t now) {
  if (!invited) board::log("invited to the computer");
  invited = true;
  heard = now;
}

void hopOn(uint32_t now) {
  if (invited) heard = now;            // otherwise the answer tells the page to close its window
}

void hopHome(const char* why) {
  if (!invited) return;
  invited = false;
  board::log("home from the computer: %s", why);
}

void followHop(uint32_t now) {
  if (invited && now - heard >= SILENCE) hopHome("the window is gone");
  const bool able = invited && !card && sign == Sign::None && !isAsleep() && !focusing() && !play.on() && !hiding() && !world.dawn && mood.mood() != Mood::Unwell;
  if (able == out) return;
  if (able && (finger.down || performing() || game.playing())) return;   // in a moment
  out = able;
  tellPages = true;
  board::log(out ? "hops to the computer" : "back in its room");
  if (!out && petIn(room)) walkIn(room, 1);
}

void patOnComputer(uint32_t now) {
  if (!out) return;
  mood.praise(now);
  if (!patted || now - patted >= MINUTE) kind(1);
  patted = now | 1;
}

bool signHas(board::Point p) {
  const int x = p.x / 4, y = p.y / 4, top = signY(room);
  return x >= 14 && x < 46 && y >= top - 2 && y < top + 20;
}

void drawBackSoon(Room shown) { canvas.draw(prop_backsoon, 17, signY(shown)); }

}  // namespace pet
