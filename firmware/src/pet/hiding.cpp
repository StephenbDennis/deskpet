#include "hiding.h"

#include "../board.h"
#include "../deskpet_art.h"
#include "dreams.h"
#include "helper.h"
#include "sounds.h"

namespace pet {
namespace {

constexpr uint32_t ASKS = 2500;           // how long an open page has to answer
constexpr uint32_t WINS = 3 * MINUTE;     // not found by then
constexpr uint32_t WAITS = MINUTE;        // with nobody looking

struct Place {
  Room room;
  int x, y;                               // of the pet, which is 40 cells wide
  int peekX, peekY;                       // how far it leans out now and then
  const Picture* front;                   // what it hides behind, if that isn't the edge of the screen or the desk
  int frontX, frontY;
};

const Place ALL[PLACES] = {
    {Room::Living, 48, 29, -5, 0, &front_plant, front_plant_x, front_plant_y},
    {Room::Living, -31, 28, 6, 0, nullptr, 0, 0},
    {Room::Desk, 12, 50, 0, -10, nullptr, 0, 0},
    {Room::Bedroom, 10, 72, 0, -10, nullptr, 0, 0},
    {Room::Bedroom, -31, 27, 6, 0, nullptr, 0, 0},
    {Room::Playroom, 47, 32, -5, 0, &front_blocks, front_blocks_x, front_blocks_y},
    {Room::Workshop, 34, 34, 0, -9, &front_computer, front_computer_x, front_computer_y},
};

int place = -1;                           // or -1 when it isn't hiding
bool asking = false, onPage = false;      // the web page
uint32_t since = 0;
Room lookedIn = Room::Playroom;

bool leaning(uint32_t now) {
  uint32_t t = now - since, every = t < MINUTE ? 5000 : 2500;   // less careful after a while
  return t % every >= every - 1300;
}

}  // namespace

bool hiding() { return place >= 0; }
bool hidesOnPage() { return hiding() && (onPage || asking); }

void hideIn(int where, uint32_t now) {
  place = where;
  onPage = asking = false;
  since = now;
  lookedIn = room;
  tellPages = true;
  say(Sound::Poof);
  board::log("hides");
}

void startHiding(uint32_t now) {
  if (elsewhere() || card || focusing() || game.playing() || performing() || !cheerful()) return;
  static int last = -1;
  int next;
  do next = randomBelow(PLACES);
  while (next == last);
  last = next;
  hideIn(next, now);
  asking = randomBelow(3) == 0;
}

void pageHosts() {
  if (!hiding() || !asking) return;
  asking = false;
  onPage = true;
  board::log("hides on the web page");
}

bool hiddenAt(board::Point p) {
  if (!hiding() || hidesOnPage() || ALL[place].room != room) return false;
  const Place& at = ALL[place];
  int left = at.x + 2, right = at.x + 38, top = at.y - 4, bottom = room == Room::Desk ? 60 : at.y + 40;
  if (right < 14) right = 14;             // a finger is wider than what shows
  if (left > Canvas::W - 14) left = Canvas::W - 14;
  if (top > Canvas::H - 14) top = Canvas::H - 14;
  int x = p.x / 4, y = p.y / 4;
  return x >= left && x < right && y >= top && y < bottom;
}

void comeOut(const char* why) {
  if (!hiding()) return;
  bool left = !hidesOnPage() && ALL[place].room == room && ALL[place].x < 0;
  place = -1;
  asking = onPage = false;
  tellPages = true;
  board::log("comes out: %s", why);
  if (petIn(room)) walkIn(room, left ? -1 : 1);
}

void findPet(uint32_t now) {
  if (!hiding()) return;
  board::log("found after %u seconds", (unsigned)((now - since) / 1000));
  say(Sound::Giggle);
  comeOut("found");
  remember(Dream::Box);
  mood.praise(now);
  kind(1);
  treated(Nature::Cheeky, 1);
}

void followHiding(uint32_t now) {
  if (!hiding()) return;
  if (asking && now - since >= ASKS) {
    asking = false;                       // no page is open, so a room it is
    tellPages = true;
  }
  if (card || sign != Sign::None || isAsleep() || focusing() || world.dawn || !cheerful()) return comeOut("something came up");
  if (now - since >= WINS) {
    comeOut("it wins");
    if (isWithin(WAITS, lastFinger, now)) mood.achieve(now);
    return;
  }
  uint32_t patience = onPage ? 2 * WAITS : WAITS;
  if (now - since >= patience && !isWithin(patience, lastFinger, now)) return comeOut("nobody is looking");
  if (room == lookedIn) return;
  lookedIn = room;
  if (!hidesOnPage() && ALL[place].room == room) say(Sound::Giggle);   // can't help it
}

void drawHidden(Room shown) {
  const uint32_t now = world.now;
  if (now - since < 700 && shown == Room::Playroom) canvas.draw(prop_smoke, petX() + 2, 37 - (int)(now - since) / 200);
  if (now - since < 700 || hidesOnPage() || ALL[place].room != shown) return;
  const Place& at = ALL[place];
  bool out = leaning(now);
  int x = at.x + (out ? at.peekX : 0), y = at.y + (out ? at.peekY : 0);
  drawHead(x, y, now % 2600 < 140);
  if (at.front) canvas.draw(*at.front, at.frontX, at.frontY);
}

}  // namespace pet
