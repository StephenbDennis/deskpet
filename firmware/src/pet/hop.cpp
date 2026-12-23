#include "hop.h"

#include <math.h>

#include "../board.h"
#include "../deskpet_art.h"
#include "control.h"
#include "helper.h"
#include "sounds.h"

namespace pet {
namespace {

constexpr uint32_t SILENCE = 150000;   // without word from the page, the window must be gone

constexpr uint32_t TAG_SILENCE = 25000;

enum class Place : uint8_t { Home, Window, Field };   // it is only ever in one
Place place = Place::Home;
bool invited = false, tagging = false;                // to the window, and into the field for cursor tag
uint32_t heard = 0, tagHeard = 0, patted = 0;

bool canLeave() {   // nothing needs it at home
  return !card && sign == Sign::None && !isAsleep() && !focusing() && !hiding() && !world.dawn && mood.mood() != Mood::Unwell;
}

void followVisit(uint32_t now) {
  if (invited && now - heard >= SILENCE) hopHome("the window is gone");
  if (tagging && now - tagHeard >= TAG_SILENCE) leaveTag("the page is gone");
  const bool able = canLeave();
  if (!able) leaveTag("something came up");   // a game can't wait, unlike the window
  const Place next = !able ? Place::Home : tagging ? Place::Field : invited ? Place::Window : Place::Home;
  if (next == place) return;
  if (place == Place::Home && (finger.down || performing() || game.playing())) return;   // in a moment
  place = next;
  tellPages = true;
  board::log(place == Place::Field ? "hops into the field" : place == Place::Window ? "hops to the computer" : "back in its room");
  if (petIn(room)) walkIn(room, 1);
}

// Pulling the cursor. The page says how far it still is to a spot inside the window, ten
// times a second. Each time the pet goes at most half of that, so it can't overshoot.
constexpr uint32_t STALE = 400, LONGEST = 10000, BREATHER = 1500;   // without word, in one go, and before the next
constexpr float FARTHEST = 400, SPEED = 140;                       // in pixels, and pixels a second
bool holding = false, tired = false;
float toX = 0, toY = 0;
uint32_t began = 0, asked = 0, moved = 0, ended = 0, followed = 0;

void followPull(uint32_t now) {
  followed = now;
  if (tired && now - ended >= BREATHER) tired = false;
  if (!holding) return;
  if (place != Place::Window || silenced || !pace() || finger.down || !control.ready() || now - asked >= STALE || now - began >= LONGEST) return releaseCursor();
  const float far = hypotf(toX, toY), step = fminf(far, SPEED * (now - moved) / 1000);
  moved = now;
  if (far < 0.5f) return;
  const float x = toX * step / far, y = toY * step / far;
  toX -= x;
  toY -= y;
  control.move(x, y);
  control.flush();
}

int signY(Room r) { return r == Room::Desk ? 34 : 49; }

}  // namespace

bool away() { return place != Place::Home; }
bool inField() { return place == Place::Field; }
int hopState() { return place == Place::Window ? 1 : invited ? 2 : 0; }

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

void joinTag(uint32_t now) {
  if (!canLeave() || mood.mood() == Mood::Grumpy) return;   // the page sees that it stays at home
  tagging = true;
  tagHeard = now;
  mood.invite(now);
}

void stayInTag(uint32_t now) {
  if (tagging) tagHeard = now;
}

void leaveTag(const char* why) {
  if (!tagging) return;
  tagging = false;
  board::log("out of cursor tag: %s", why);
}

bool pulling() { return holding; }

void pullCursor(float x, float y) {
  const uint32_t now = board::now();
  if (place != Place::Window || silenced || !pace() || finger.down || !control.ready() || !(hypotf(x, y) <= FARTHEST)) return;
  if (!holding) {
    if (now - followed > 200) return;    // a page covers the pet
    if (control.active() || tired) return;
    holding = true;
    began = moved = now;
    board::aimAtSender(true);
    control.begin();
    mood.calm(now);
    mood.setMischief(true);
    board::log("pulls the cursor");
  }
  asked = now;
  toX = x / 2;
  toY = y / 2;
}

void releaseCursor() {
  if (!holding) return;
  holding = false;
  tired = true;
  ended = board::now();
  control.stop();
  board::aimAtSender(false);
  mood.setMischief(false);
  board::log("lets go of the cursor");
}

void followHop(uint32_t now) {
  followVisit(now);
  followPull(now);
}

void patOnComputer(uint32_t now) {
  if (place != Place::Window) return;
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
