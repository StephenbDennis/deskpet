// The pet's main loop: senses, touch, the passing of time, and the light.
#include "pet.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../board.h"
#include "decor.h"
#include "dreams.h"
#include "doodles.h"
#include "hands.h"
#include "hiding.h"
#include "hop.h"
#include "intro.h"
#include "light.h"
#include "control.h"
#include "helper.h"
#include "pages.h"
#include "scene.h"
#include "sounds.h"
#include "weather.h"
#include "web.h"

namespace pet {

std::string chosenName;
Animal animal = Animal::Owl;
bool animalChosen = false;
Canvas canvas;
MoodEngine mood;
Settings settings;
Finger finger;
BootButton boot;
World world = {};
Reminders reminders;
Tasks tasks;
Countdown timer;
BallGame game;
Growth growth;

Date today;
Room room = Room::Living;
uint32_t roomSince = 0;
bool lampLit = false;
int treats = 0;
uint32_t ateAt = 0;
int card = 0;
Outfit outfit = Outfit::None;
int found = -1;
uint32_t askedAt = 0;
bool cardFault = false;
bool tellPages = false;
bool screenOn = true;
bool silenced = false;
uint32_t lastFinger = 0;

uint32_t randomBelow(uint32_t n) {
  static uint32_t s = 0;
  if (s == 0) s = board::micros() | 1;
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s % n;
}

int pace() {
  static const int PACES[] = {0, 400, 280, 200, 140, 100, 70, 50, 35, 25, 15};   // percent of the usual time, by activity
  return PACES[settings.activity < 0 ? 0 : settings.activity > 10 ? 10 : settings.activity];
}

uint32_t paced(uint32_t ms) { return pace() ? ms / 100 * pace() : UINT32_MAX; }

namespace {

constexpr uint32_t FRAME_MS = 40;
constexpr int EDGE = 40;        // swipes down that start above this open the settings
constexpr int SIDE = 24;        // swipes that start this close to a side change rooms
constexpr int MOVED = 24;       // pixels before a touch counts as a stroke
constexpr int COVERED = 500;    // how much more the light sensor reads under a finger
constexpr uint32_t PICKED_UP = 600;            // a finger resting on the pet this long, in milliseconds
constexpr float DIZZY_AFTER = 2.5f * 6.2832f;   // circling this far around the pet, in radians
constexpr int RUB = 600;        // pixels a second; faster than this tickles
constexpr int PETTED = 150, CUDDLED = 1500;   // strokes this long, in pixels, count

uint32_t lastTouch;
uint32_t silencedUntil;
int level = 0;
uint32_t lampOffAt = 0;         // The pet puts the lamp out after getting into bed
uint32_t hidingSince = 0;       // peekaboo, or 0
int64_t dawnSeen = 0;           // the sunrise alarm was noticed at this time
RoomLight roomLight;
int lightReading = 0;           // averaged over a few seconds

// ---------------------------------------------------------------- growing

}  // namespace

void kind(int points) {
  if (growth.kindness(points)) saveGrowth();
}

void treated(Nature n, int points) {
  Nature before = growth.nature();
  if (!growth.treated(n, points)) return;
  saveGrowth();
  if (growth.nature() != before) board::log("nature: %s", natureName(growth.nature()));
}

namespace {

Trick trickOf(Gift g) {
  switch (g) {
    case Gift::Twirl: return Trick::Twirl;
    case Gift::Somersault: return Trick::Somersault;
    case Gift::Juggling: return Trick::Juggling;
    case Gift::Vanishing: return Trick::Vanishing;
    default: return Trick::None;
  }
}

Trick anyTrick() {   // one the pet has shown off already, and not the same twice in a row
  static Trick last = Trick::None;
  Trick known[TRICKS] = {Trick::Wave};
  int n = 1, wanted;
  for (int i = 0; i < growth.shown(); i++)
    if (trickOf((Gift)i) != Trick::None) known[n++] = trickOf((Gift)i);
  do wanted = randomBelow(n);
  while (n > 1 && known[wanted] == last);
  return last = known[wanted];
}

// ---------------------------------------------------------------- treats and tasks

void setTreats(int n) {
  treats = n < 0 ? 0 : n > 99 ? 99 : n;
  board::saveNumber("treats", treats);
  tellPages = true;
}

void giveTreat(uint32_t now) {
  if (!treats || isAsleep() || (ateAt && now - ateAt < 2500)) return;
  setTreats(treats - 1);
  ateAt = now;
  say(Sound::Crunch);
  const bool bedtime = mood.mood() == Mood::Sleepy;
  if (!mood.snack(now)) mood.praise(now);
  else if (bedtime) board::log("stays up a little longer");
  kind(1);
  remember(Dream::Cookie);
  board::log("treat, %d left", treats);
}

void newDay() {
  static uint32_t counted = 0;
  int64_t t = board::localTime();
  if (t < REAL_DATE) {   // no date: count 24 hours at a time
    if (world.now - counted < 24 * HOUR) return;
    counted = world.now;
    growth.newDay();
    return saveGrowth();
  }
  int day = t / 86400;
  if (day == board::loadNumber("day", 0)) return;
  board::saveNumber("day", day);
  counted = world.now;
  growth.newDay();
  saveGrowth();
  tasks.clearDone();   // finished tasks leave the wall
  board::saveText("tasks", tasks.save());
  tellPages = true;
}

}  // namespace

void saveGrowth() {
  board::saveText(mine("growth").c_str(), growth.save());
  mood.setNature(growth.nature());
  tellPages = true;
}

bool owns(Outfit o) {
  switch (o) {
    case Outfit::Scarf: return growth.has(Gift::Scarf);
    case Outfit::Hat: return growth.has(Gift::Hat);
    case Outfit::Crown: return growth.has(Gift::Crown);
    default: return true;
  }
}

void wear(Outfit o) {
  outfit = o;
  board::saveNumber(mine("outfit").c_str(), (int)o);
  board::log("outfit %d", (int)o);
}

std::string petName() { return chosenName.empty() ? UNNAMED : chosenName; }

void setName(const std::string& name) {
  chosenName = name;
  board::saveText(mine("name").c_str(), name);
  board::setName(name);
  board::log("named %s", name.c_str());
  tellPages = true;
}

const char* animalName(Animal a) {
  static const char* const NAMES[ANIMALS] = {"owl", "fox", "dragon", "fairy"};
  return NAMES[(int)a];
}

void become(Animal a) {
  if (!animalChosen) {   // from the web page of before there was a parcel
    adopt(a, chosenName);
    introWanted = Intro::Hello;
    return;
  }
  if (a == animal) return;
  animal = a;
  board::saveNumber(mine("animal").c_str(), (int)a);
  board::log("animal: %s", animalName(a));
  changeLooks();
  tellPages = true;
}

void playWith(Toy t) {
  game.setToy(t);
  board::saveNumber(mine("toy").c_str(), (int)t);
  board::log("toy %d", (int)t);
}

void gotSomethingDone(bool lastOfTheDay) {
  setTreats(treats + 1);
  kind(2);
  remember(lastOfTheDay ? Dream::Trophy : Dream::Cookie);
  if (lastOfTheDay) mood.achieve(world.now);
  else mood.praise(world.now);
}

void hush() {
  silenced = true;
  silencedUntil = board::now() + HOUR;
}

void markTask(int id, bool done) {
  if (!tasks.setDone(id, done)) return;
  board::log("task %s", done ? "done" : "open again");
  if (done) gotSomethingDone(tasks.open() == 0 && tasks.all().size() > 1);
  else setTreats(treats - 1);
  board::saveText("tasks", tasks.save());
}

namespace {

// ---------------------------------------------------------------- touch

enum class Opens { Nothing, Settings, Fault, Tasks, Timer, NightLight, Reminders, Paper, Letter, Pad, Weather, Touchpad, Media, Shortcuts };

struct Touch {
  board::Point start = {0, 0}, last = {0, 0};
  uint32_t began = 0, mark = 0;        // speed is measured from the mark
  int travelled = 0, atMark = 0, stroked = 0;
  bool fast = false, tickled = false;
  bool active = false, moved = false, fromSide = false, rubbing = false, rested = false, carrying = false;
  float angle = 0, turned = 0;         // around the pet
  bool angled = false;
  Mood met = Mood::Content;            // how the pet felt before it noticed the finger
} touch;

void noteTouch(uint32_t now) {
  lastTouch = now;
  mood.touched(now);
}

void changeRoom(int by) {
  int next = (int)room + by;
  if (next < 0 || next >= ROOMS) return;
  walkIn((Room)next, by);
  board::log("room %d", next);
}

bool overPet(board::Point p) {
  int x = p.x / 4 - petX();
  return petIn(room) && x >= 5 && x < 35 && p.y / 4 >= 28;
}

// A tap on something in the room. Returns false if there was nothing there.
bool tapThing(board::Point p, uint32_t now, Opens& page) {
  if (card) return false;
  if (room == Room::Living && party() && CAKE_AREA.has(p)) return tapCake(now), true;
  if (overWindow(room, p) && hasWeather()) {
    page = Opens::Weather;
    return true;
  }
  if (CLOCK_AREA.has(p) && world.clock >= 0 && !(room == Room::Playroom && BOX_AREA.has(p))) {
    page = room == Room::Desk && (timer.left(now) || focusing()) ? Opens::Timer : Opens::Reminders;   // whichever it shows
    return true;
  }
  switch (room) {
    case Room::Living:
      if (paperHere() && PAPER_AREA.has(p)) page = Opens::Paper;
      else if (NOTES_AREA.has(p) && tasks.open()) page = Opens::Tasks;
      return page != Opens::Nothing;
    case Room::Desk:
      if (CLIPBOARD_AREA.has(p)) page = Opens::Tasks;
      else if (HOURGLASS_AREA.has(p)) page = Opens::Timer;
      else if (BOOK_AREA.has(p) && !focusing()) page = Opens::Pad;
      return page != Opens::Nothing;
    case Room::Playroom:
      if (overPet(p)) return false;
      if (BOX_AREA.has(p)) {
        if (hiding()) comeOut("given up");
        else startHiding(now);
      } else if (HANDS_AREA.has(p)) {
        startHands(now);
      } else if (FRAME_AREA.has(p) && hasPicture() && !game.playing()) {
        page = Opens::Letter;
      } else if (JAR_AREA.has(p)) {
        if (treats) comeOut("smelled a treat");
        giveTreat(now);
      } else if (TOYS_AREA.has(p)) {   // the next toy the pet has
        int next = (int)game.toy() + 1;
        bool have = next <= 2 && growth.has(next == 1 ? Gift::StarBall : Gift::Plane);
        if (have || next > 1) playWith(have ? (Toy)next : Toy::Ball);
      } else {
        return false;
      }
      return true;
    case Room::Bedroom:
      if (!LAMP_AREA.has(p)) return false;
      lampLit = !lampLit;
      lampOffAt = 0;
      return true;
    case Room::Workshop:
      if (COMPUTER_AREA.has(p)) page = Opens::Touchpad;
      else if (RADIO_AREA.has(p)) page = Opens::Media;
      else if (PANEL_AREA.has(p)) page = Opens::Shortcuts;
      return page != Opens::Nothing;
  }
  return false;
}

// Throws the ball if the finger left the glass quickly and in a straight line.
bool flick(int dx, int dy, uint32_t took) {
  int far = abs(dx) + abs(dy);
  if (room != Room::Playroom || card || isAsleep() || elsewhere() || took == 0 || took > 500 || far < 40 || touch.travelled > far * 3 / 2) return false;
  float seconds = took / 1000.0f;
  game.flick(finger.at.x / 4.0f - 6, finger.at.y / 4.0f - 6, dx / 4.0f / seconds, dy / 4.0f / seconds);
  return true;
}

// Follows a finger circling around the pet. Returns true after the first full turn, when it
// is clear that this isn't petting.
bool circle(uint32_t now) {
  board::Point c = petCentre();
  int dx = finger.at.x - c.x, dy = finger.at.y - c.y;
  bool far = dx * dx + dy * dy >= 45 * 45;   // strokes across the middle don't count
  if (far) {
    float angle = atan2f(dy, dx), by = angle - touch.angle;
    if (by > 3.1416f) by -= 6.2832f;
    if (by < -3.1416f) by += 6.2832f;
    if (touch.angled && fabsf(by) < 1) touch.turned += by;
    touch.angle = angle;
  }
  touch.angled = far;
  if (fabsf(touch.turned) >= DIZZY_AFTER && cheerful() && !card) {
    touch.active = false;
    perform(Trick::Dizzy);
    kind(1);
    treated(Nature::Cheeky, 1);
    board::log("dizzy");
  }
  return fabsf(touch.turned) >= 6.2832f;
}

// Tells petting from tickling, by speed over the last half second.
void rub(uint32_t now, bool ending = false) {
  touch.rubbing = true;
  if (now - touch.mark >= (ending ? 150u : 500u)) {
    int speed = (touch.travelled - touch.atMark) * 1000 / (int)(now - touch.mark);
    touch.fast = speed > RUB;
    if (!touch.fast) touch.stroked += touch.travelled - touch.atMark;
    touch.mark = now;
    touch.atMark = touch.travelled;
  }
  if (touch.fast) {
    touch.tickled = true;
    touch.stroked = 0;
    mood.tickle(now);
  } else if (touch.stroked) {
    mood.stroke(now, touch.stroked);
    if (isAsleep() && room == Room::Bedroom && touch.stroked >= PETTED && !card) peekAtDream(now);
    if (touch.stroked >= CUDDLED && !isAsleep()) remember(Dream::Heart);
  }
}

void tapPet(uint32_t now, Opens& page) {
  Mood m = mood.mood();
  if (m == Mood::Unwell) {
    page = Opens::Fault;
    return;
  }
  if (m == Mood::Focused && focusing()) {   // the time left
    page = Opens::Timer;
    return;
  }
  if (m == Mood::Worried && sign != Sign::None) return answerSign(now);
  if (holdsLetter()) {
    page = Opens::Letter;
    return;
  }
  if (m == Mood::Curious && found >= 0) {
    askedAt = now | 1;
    return;
  }
  if (touch.met == Mood::Daydreaming && !card) return showMade(now);
  if (m == Mood::Playful && room != Room::Playroom) return walkIn(Room::Playroom, 1);   // yes, let's play
  if (!performing() && cheerful()) {
    bool asked = m == Mood::Happy || m == Mood::Loving || m == Mood::Excited;
    bool cheeky = m == Mood::Content && growth.nature() == Nature::Cheeky && randomBelow(3) == 0;
    if (asked || cheeky) perform(anyTrick());
    if (m == Mood::Proud) perform(Trick::Wave);   // high five
    if (performing()) {
      board::log("trick");
      kind(1);
      treated(Nature::Cheeky, 1);
    }
  }
  mood.poke(now);
  if (cheerful() && !performing()) say(Sound::Boop);   // the last straw brings a hmph instead
}

// Turns touches into feelings and actions. Returns the page a touch opens, if any.
Opens handleTouch(uint32_t now) {
  Opens page = Opens::Nothing;
  if (finger.down) noteTouch(now);
  if (finger.pressed) {
    touch = {};
    touch.start = touch.last = finger.at;
    touch.began = touch.mark = now;
    touch.met = mood.mood();
    touch.fromSide = finger.at.x < SIDE || finger.at.x >= 240 - SIDE;
    touch.active = screenOn;   // the first touch on a dark screen only lights it
    return page;
  }
  if (!touch.active) return page;
  int dx = finger.at.x - touch.start.x, dy = finger.at.y - touch.start.y;
  uint32_t took = now - touch.began;
  lastFinger = now | 1;
  if (touch.carrying) {
    if (finger.down) return carry(finger.at), page;
    touch.active = touch.carrying = false;
    letGo();
    return page;
  }
  if (finger.down) {
    touch.travelled += abs(finger.at.x - touch.last.x) + abs(finger.at.y - touch.last.y);
    touch.last = finger.at;
    if (abs(dx) + abs(dy) > MOVED) touch.moved = true;
    if (touch.start.y < EDGE && dy > 70 && abs(dx) < 60) {
      touch.active = false;
      return Opens::Settings;
    }
    if (touch.fromSide && abs(dx) > 70 && abs(dy) < 60 && (dx > 0) == (touch.start.x < 120)) {
      touch.active = false;
      changeRoom(dx > 0 ? -1 : 1);
    } else if (touch.moved && touch.start.y >= EDGE && !touch.fromSide && petIn(room)) {
      if (!circle(now) && (room != Room::Playroom || overPet(touch.start))) rub(now);
    } else if (!touch.moved && took >= PICKED_UP && !touch.rested && overPet(touch.start)) {
      touch.rested = true;   // one try, so a finger that coaxes the pet back doesn't then lift
      touch.carrying = lift();
      if (!touch.carrying) return page;
      carry(finger.at);
      board::log("picked up");
      say(Sound::Whee);
    } else if (!touch.moved && took >= 800) {
      if (room == Room::Bedroom && LAMP_AREA.has(touch.start)) {
        touch.active = false;
        return Opens::NightLight;
      }
      if (took >= 1000) mood.hold(now);
      if (took >= 1500 && focusing() && overPet(touch.start)) {
        touch.active = false;
        endFocus();
      }
    }
  } else if (finger.released) {
    touch.active = false;
    if (touch.moved) {
      if (flick(dx, dy, took)) return page;
      if (touch.rubbing) rub(now, true);
      if (touch.tickled) treated(Nature::Cheeky, 2);
      else if (touch.stroked >= PETTED) treated(Nature::Cuddly, touch.stroked >= CUDDLED ? 3 : 1);
      if (touch.tickled || touch.stroked >= PETTED) kind(1);
    } else if (took < 600 && hiddenAt(touch.start)) {
      findPet(now);
    } else if (took < 600 && away() && signHas(touch.start)) {
      leaveTag("called");
      hopHome("called");
    } else if (took < 600 && !tapThing(touch.start, now, page) && petIn(room)) {
      tapPet(now, page);
    }
  }
  return page;
}

void openPage(Opens page) {
  static const char* const NAMES[] = {"", "settings", "explanation", "tasks", "timer", "night light", "reminders", "morning paper", "letter", "doodle pad", "weather", "touchpad", "media keys", "shortcuts"};
  board::log("%s opened", NAMES[(int)page]);
  switch (page) {
    case Opens::Settings: showSettings(settings, finger, boot); break;
    case Opens::Fault: showFault(); break;
    case Opens::Tasks: showTasks(); break;
    case Opens::Timer: showTimer(); break;
    case Opens::NightLight: showNightLight(); break;
    case Opens::Reminders: showReminders(); break;
    case Opens::Paper: showPaper(); break;
    case Opens::Letter: showLetter(); break;
    case Opens::Pad: showPad(); break;
    case Opens::Weather: showWeather(); break;
    case Opens::Touchpad: showControls(Tab::Touchpad); break;
    case Opens::Media: showControls(Tab::Media); break;
    case Opens::Shortcuts: showControls(Tab::Shortcuts); break;
    case Opens::Nothing: break;
  }
  board::log("%s closed", NAMES[(int)page]);
}

// ---------------------------------------------------------------- senses and light

// Covering the light sensor plays peekaboo: the screen goes dark, and the pet pops up
// somewhere else when the finger lifts. Returns true if it just got dark for good.
bool peekaboo(int reading, int usual, uint32_t now) {
  if (!hidingSince) {
    bool sudden = reading > usual + COVERED && world.darkness < 40;
    if (sudden && mood.phase() == Phase::Day && !card && screenOn && !elsewhere()) hidingSince = now | 1;
    return false;
  }
  bool lifted = reading < usual + COVERED / 2;
  if (!lifted && now - hidingSince < 4000) return false;
  if (lifted) {
    placePet(randomBelow(20));
    mood.praise(now);
    noteTouch(now);
    kind(1);
    treated(Nature::Cheeky, 1);
    lastFinger = now | 1;
    say(Sound::Peekaboo);
    board::log("peekaboo");
  }
  hidingSince = 0;
  return !lifted;
}

void sense(uint32_t now) {
  static uint32_t nextLight = 0;
  static int smooth = -1;
  world.now = now;
  world.clock = clockMinutes();
  world.capsLock = board::link().capsLock;
  world.quietFrom = settings.quietFrom;
  world.quietTo = settings.quietTo;
  int64_t t = board::localTime();
  if (t < REAL_DATE) today = Date();
  else if (t / 86400 != today.number) today = dateOf(t);
  world.dawn = t < 0 || (dawnSeen && t - dawnSeen < 1800) ? 0 : sunrise(t % 86400, settings.alarm);
  if (smooth >= 0 && !reached(now, nextLight)) return;
  int reading = board::lightSensor();
  if (smooth < 0 || peekaboo(reading, smooth / 16, now)) smooth = reading * 16;
  if (!hidingSince) {
    smooth += reading - smooth / 16;
    roomLight.learn(now, reading);
  }
  nextLight = now + 200;
  lightReading = smooth / 16;
  world.darkness = roomLight.darkness(lightReading);
  if (world.darkness < 0) world.darkness = isQuiet(world) ? 100 : 0;   // it doesn't know the room yet, so it goes by the clock
}

// The alarm wakes the pet, and any touch ends it.
void followDawn(uint32_t now) {
  static bool woken = false;
  if (world.dawn < 1000) woken = false;
  if (world.dawn == 1000 && !woken) {
    woken = true;
    board::log("good morning");
    mood.wake(now);
  }
  if (world.dawn && finger.pressed) dawnSeen = board::localTime();
}

void shine(uint32_t now) {
  int target = screenLevel(world, mood, settings, now - lastTouch);
  bool visiting = room != homeRoom();   // looking around at night
  if ((card || visiting || sign != Sign::None) && target < pageLight()) target = pageLight();
  if (world.dawn) {
    int light = 255 * settings.brightness / 100 * world.dawn / 1000;
    if (target < light) target = light;
  }
  int gap = target - level;
  if (gap) level += abs(gap) < 8 ? (gap > 0 ? 1 : -1) : gap / 8;
  if (hidingSince) level = 0;
  board::backlight(level);
  screenOn = level > 0;
  if (silenced && reached(now, silencedUntil)) silenced = false;
  Colour c = silenced    ? Colour{0, 0, 0}
             : world.dawn ? sunriseColour(world.dawn, settings)
             : asking()   ? reminderColour(world, mood, settings)
             : pulling()  ? controlColour(world, mood, settings)
             : letters() && !isQuiet(world) && !focusing() ? doodleColour(world, mood, settings)
                          : ledColour(world, mood, settings);
  board::led(c.r, c.g, c.b);
}

// ---------------------------------------------------------------- the passing of time

void followRooms(uint32_t now) {
  static bool wasAsleep = false, wasDay = true;
  bool day = mood.phase() == Phase::Day && (world.clock < 0 || world.clock < EVENING_START);
  if (wasDay && !day) lampLit = true;   // lamps on in the evening
  wasDay = day;
  if (isAsleep() != wasAsleep) {
    wasAsleep = !wasAsleep;
    walkIn(homeRoom(), 1);
    if (wasAsleep) placePet(10);
    lampOffAt = wasAsleep ? (now + 3000) | 1 : 0;
  }
  if (lampOffAt && reached(now, lampOffAt)) {
    lampLit = false;
    lampOffAt = 0;
  }
  uint32_t stay = isAsleep() ? MINUTE : 3 * MINUTE;
  bool working = room == Room::Desk && timer.set();
  if (room != homeRoom() && now - lastTouch >= stay && !working) changeRoom(homeRoom() < room ? -1 : 1);
  mood.setPlaying(room == Room::Playroom || hiding());
}

void followGame(uint32_t now) {
  static uint32_t last = 0;
  float seconds = (now - last) / 1000.0f;
  last = now;
  if (room != Room::Playroom || isAsleep()) return;
  game.step(seconds > 0.1f ? 0.1f : seconds);
  if (!game.justCaught()) return;
  remember(game.toy() == Toy::Ball ? Dream::Ball : game.toy() == Toy::StarBall ? Dream::StarBall : Dream::Plane);
  say(Sound::Catch);
  mood.praise(now);
  kind(1);
  treated(Nature::Cheeky, 1);
  board::log("caught, %d in a row", game.streak());
}

// The pet shows something new just after a touch, so it never calls for attention.
void followGrowth(uint32_t now) {
  static uint32_t lastShown = 0;
  if (found >= 0 && !askedAt && mood.mood() != Mood::Curious) found = -1;   // nobody asked; it is there anyway
  if (growth.shown() >= growth.unlocked() || !lastFinger || finger.down) return;
  if (lastShown && now - lastShown < 20 * HOUR) return;
  uint32_t since = now - lastFinger;
  if (since < 1000 || since > 5000 || since > now) return;
  Mood m = mood.mood();
  bool ready = m == Mood::Content || m == Mood::Happy || m == Mood::Loving || m == Mood::Playful;
  if (!ready || card || performing() || game.playing() || mood.phase() != Phase::Day) return;
  Gift g = (Gift)growth.shown();
  growth.showOff();
  saveGrowth();
  lastShown = now | 1;
  board::log("new: %s", giftName(g));
  if (trickOf(g) == Trick::None) {
    found = (int)g;
    return mood.wonder(now);
  }
  mood.achieve(now);
  perform(trickOf(g));
}

// Put down again, however that came about.
void followFlight(uint32_t now) {
  if (touch.carrying && !(touch.active && finger.down)) {   // something else took over the touch
    touch.carrying = false;
    letGo();
  }
  if (!justLanded()) return;
  board::log("landed");
  say(Sound::Land);
  mood.praise(now);
  kind(1);
  treated(Nature::Cuddly, 1);
}

// Giggles while tickled, and coos while petted.
void keepTalking(uint32_t now) {
  static uint32_t next = 0;
  if (!finger.down || !reached(now, next)) return;
  bool giggling = mood.tickled(now), cooing = mood.mood() == Mood::Loving && mood.feltFor(now) >= 2500;
  if (!giggling && !cooing) return;
  next = now + (giggling ? 900 : 3500);
  say(giggling ? Sound::Giggle : Sound::Coo);
}

// A freshly happy pet shows a trick, once it knows one.
void showOff(uint32_t now) {
  static bool ready = false;
  if (mood.mood() != Mood::Happy) ready = true;
  else if (ready && mood.feltFor(now) >= 2500 && !finger.down) {
    ready = false;
    Trick t = anyTrick();
    if (t != Trick::Wave && !card && !performing()) perform(t);
  }
}

// What the pet starts unasked: a wave or a trick, and in the upper half of the scale now and
// then an invitation to play. Always silent, and only while nobody needs it.
void beActive(uint32_t now) {
  static uint32_t tricked = 0, invited = 0;
  bool free = mood.mood() == Mood::Content && mood.phase() == Phase::Day && room == Room::Living && screenOn && !card && !timer.set();
  if (silenced || !free || performing() || now - lastTouch < paced(20 * MINUTE)) return;
  if (now - tricked >= paced(HOUR)) {
    tricked = now;
    board::log("a trick unasked");
    return perform(anyTrick());
  }
  if (settings.activity <= 5 || now - invited < paced(3 * HOUR)) return;
  invited = now;
  board::log("an invitation to play");
  mood.invite(now);
}

void logStatus() {
  char clock[8] = "not set";
  if (world.clock >= 0) snprintf(clock, sizeof(clock), "%02d:%02d", world.clock / 60 % 24, world.clock % 60);
  board::log("status: up %u min, %s, room %d, clock %s, light %d of %d to %d, darkness %d%%, screen %d, touch chip %s, LED %s, bluetooth %s, free RAM %u KB, least stack left %u bytes", (unsigned)(world.now / MINUTE),
             moodName(mood.mood()), (int)room, clock, lightReading, roomLight.brightest(), roomLight.darkest(), world.darkness, level, board::touchFound() ? "fine" : "SILENT", board::ledLit() ? "lit" : "dark", board::linkReport().c_str(), (unsigned)(board::freeMemory() >> 10), (unsigned)board::leastStack());
}

void backToPet() {   // after something covered the whole screen
  uint32_t now = board::now();
  noteTouch(now);
  sense(now);
  card = 0;            // drawn again if it is still due
  drawScene(true);
}

void handleMessages() {   // JSON from the web page, or a word typed over USB
  std::string text;
  int h, m;
  bool fromComputer;
  while (board::receive(text, fromComputer)) {
    if (handleJson(text, fromComputer)) continue;
    if (sscanf(text.c_str(), "time %d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60) {
      int64_t t = board::localTime();
      board::setLocalTime((t < 0 ? 0 : t / 86400 * 86400) + h * 3600 + m * 60);
      board::log("clock set to %02d:%02d", h, m);
    } else if (text == "status") {
      logStatus();
    } else if (sscanf(text.c_str(), "trick %d", &m) == 1 && m > 0 && m < TRICKS) {
      perform((Trick)m);
    } else if (text.compare(0, 6, "sound ") == 0) {
      for (int i = 0; i < SOUNDS; i++)
        if (text.substr(6) == soundName((Sound)i)) tryOut((Sound)i);
    } else if (sscanf(text.c_str(), "focus %d", &m) == 1 && m >= 0 && m <= 90) {
      m ? startFocus(m) : endFocus();
    } else if (sscanf(text.c_str(), "hide %d", &m) == 1 && m >= 0 && m < PLACES) {
      hideIn(m, world.now);
    } else if (text.compare(0, 7, "animal ") == 0) {
      for (int i = 0; i < ANIMALS; i++)
        if (text.substr(7) == animalName((Animal)i)) become((Animal)i);
    } else if (text.compare(0, 5, "mood ") == 0) {   // shows an emotion for a minute
      for (int i = 0; i < MOODS; i++)
        if (text.substr(5) == moodName((Mood)i)) mood.show((Mood)i, world.now, MINUTE);
    } else if (sscanf(text.c_str(), "room %d", &m) == 1 && m >= 0 && m < ROOMS) {
      walkIn((Room)m, 1);
      noteTouch(world.now);
    } else {
      board::log("commands: status, time 14:20, mood happy, animal fox, room 2, trick 1, focus 25, sound chirp");
    }
  }
}

void followCapsLock() {
  static bool on = false;
  if (world.capsLock == on) return;
  on = !on;
  board::log("caps lock %s", on ? "on" : "off");
}

void followComputer(uint32_t now) {
  static bool here = false, everSeen = false;
  static uint32_t left = 0;
  if (board::link().computer == here) return;
  here = !here;
  board::log("computer %s", here ? "connected" : "disconnected");
  if (!here) left = now;
  else if (!everSeen || now - left >= 10 * MINUTE) mood.welcome(now);   // back at the desk
  everSeen = true;
  tellPages = true;
}

}  // namespace

void answerPages() {
  handleMessages();
  if (!tellPages) return;
  tellPages = false;
  tellState();
}

namespace {

void run() {
  loadSettings(settings);
  roomLight.recall(board::loadNumber("brightest", -1), board::loadNumber("darkest", -1));
  reminders.load(board::loadText("reminders"));
  tasks.load(board::loadText("tasks"));
  treats = board::loadNumber("treats", 0);
  loadPet();
  loadDoodles();
  loadWeather();
  installArt();
  board::log("the last run lasted %d minutes", board::loadNumber("minutes", 0));

  uint32_t start = board::now(), nextFrame = start, nextRecord = start + 5 * MINUTE;
  lastTouch = start;
  sense(start);
  drawScene(true);
  board::log("mood: %s", moodName(mood.mood()));
  Mood logged = mood.mood();
  if (!animalChosen) introWanted = Intro::Parcel;   // Left alone, an owl stands in, and the parcel comes back another time

  for (;;) {
    board::wait(10);
    uint32_t now = board::now();
    finger.poll();
    boot.poll();
    sense(now);
    followDawn(now);
    if (board::link().passkey) {
      if (control.active()) control.stop();
      showPasskey();
      backToPet();
      now = world.now;
    }
    Opens page = Opens::Nothing;
    if (remind()) {
      noteTouch(now);
      touch.active = false;
    } else {
      Mood before = mood.mood();
      page = handleTouch(now);
      Mood after = mood.mood();
      if (after != before && (after == Mood::Grumpy || after == Mood::Startled)) treated(Nature::Shy, 4);
      if (before == Mood::Startled && after != before && finger.down) treated(Nature::Cuddly, 3);   // coaxed back
    }
    if (page != Opens::Nothing) {
      releaseCursor();   // nothing moves it while a page is open
      openPage(page);
      backToPet();
      now = world.now;
      tellPages = true;
    } else if (boot.pressed && pulling()) {
      releaseCursor();
      hush();
      board::log("control stopped");
    } else if (boot.pressed) {
      if (silenced) silenced = false;
      else hush();
      board::log("quiet %s", silenced ? "for an hour" : "off");
    }
    mood.setUnwell(cardFault);
    followFocus(now);
    mood.update(world);
    followSigns(now);
    followRooms(now);
    followGame(now);
    followFlight(now);
    keepTalking(now);
    followHiding(now);
    followHands(now);
    followDreams();
    followHop(now);
    if (introWanted != Intro::None && !elsewhere()) {
      const Intro wanted = introWanted;
      introWanted = Intro::None;
      while (!introduce(wanted) && board::link().passkey) showPasskey();
      backToPet();
      now = world.now;
      tellPages = true;
    }
    followPaper();
    if (!elsewhere()) {
      followParty(now);
      followGrowth(now);
      showOff(now);
      beActive(now);
    }
    if (timer.unanswered(now) >= 30 * MINUTE) timer.stop();   // nobody was there
    if (mood.mood() != logged) {
      logged = mood.mood();
      board::log("mood: %s", moodName(logged));
      sayMood(logged);
      tellPages = true;
    }
    followComputer(now);
    followCapsLock();
    followWeather(now);
    answerPages();
    if (reached(now, nextFrame)) {
      nextFrame = now + FRAME_MS;
      if (screenOn && !hidingSince) drawScene();
      shine(now);
    }
    if (reached(now, nextRecord)) {   // shows how long a battery lasted
      nextRecord = now + 5 * MINUTE;
      board::saveNumber("minutes", (now - start) / MINUTE);
      if (abs(roomLight.brightest() - board::loadNumber("brightest", -1)) + abs(roomLight.darkest() - board::loadNumber("darkest", -1)) > 40) {
        board::saveNumber("brightest", roomLight.brightest());
        board::saveNumber("darkest", roomLight.darkest());
      }
      newDay();
      logStatus();
    }
  }
}

}  // namespace
}  // namespace pet

void runPet() { pet::run(); }
