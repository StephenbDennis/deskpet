#include "intro.h"

#include <stdio.h>

#include "../board.h"
#include "../deskpet_art.h"
#include "decor.h"
#include "scene.h"
#include "sounds.h"
#include "ui.h"

namespace pet {
namespace {

constexpr uint32_t PATIENCE = 2 * MINUTE, FRAME = 40;
constexpr uint32_t TILE = 0xF8E4C6, KEY = 0xF8E4C6;
constexpr int LEFT = 8, TOP = 42, WIDE = 110, TALL = 114, GAP = 4;   // the pets to choose from, two by two
constexpr int KEYS = 104, KEY_W = 40, KEY_H = 35, BOTTOM = 284;      // the keyboard, and the buttons below it

enum class Step : uint8_t { Parcel, Choose, Name };
Step step = Step::Parcel;
bool interrupted = false;   // by a pairing code, so it goes on from there
Animal who = Animal::Owl;
std::string called;

const char* const ANIMAL_NAMES[ANIMALS] = {"Owl", "Fox", "Dragon", "Fairy"};
const char* const IDEAS[ANIMALS][4] = {{"Hoot", "Archie", "Luna", "Olive"}, {"Rusty", "Maple", "Ember", "Copper"}, {"Basil", "Spark", "Cinder", "Moss"}, {"Clover", "Willow", "Fern", "Pip"}};

struct Page : PageWait {   // a page that also listens to the web page, and may move
  using PageWait::PageWait;
  bool next(board::Point& at, bool moving) {
    bool open = touch(at, FRAME);
    const uint32_t now = world.now = board::now();
    world.clock = clockMinutes();   // for the quiet hours
    if (!open) return false;
    if (at.x >= 0) lastFinger = now | 1;   // it may make a sound
    answerPages();
    if (introWanted != Intro::None) return false;   // the web page was quicker
    if (moving) drawScene();
    Colour c = silenced ? Colour{0, 0, 0} : ledColour(world, mood, settings);
    board::led(c.r, c.g, c.b);
    return true;
  }
};

void drawTile(Animal a, bool chosen) {
  const int x = LEFT + (int)a % 2 * (WIDE + GAP), y = TOP + (int)a / 2 * (TALL + GAP);
  g().fillRoundRect(x, y, WIDE, TALL, 10, chosen ? BUTTON : TILE);
  if (chosen) g().fillRoundRect(x + 3, y + 3, WIDE - 6, TALL - 6, 8, TILE);
  drawPortrait(a, x + (WIDE - 80) / 2, y + 6);
  g().setFont(&fonts::DejaVu18);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(INK);
  g().drawString(ANIMAL_NAMES[(int)a], x + WIDE / 2, y + 98);
}

void showBelow(const char* text, const char* above) {   // under the parcel
  card = INTRO_CARD;
  showParcel(Parcel::Closed);
  drawCard(text, above, "Not now", "Open it");
}

// ---------------------------------------------------------------- the steps; each returns false if nobody answered

bool openParcel(bool& open) {
  showBelow("Something inside is wriggling", "A parcel for you!");
  drawScene(true);
  Page page(PATIENCE);
  for (board::Point at; page.next(at, true);) {
    if (at.y < BUTTONS - 6) {
      if (at.y >= 0) say(Sound::Boop), showParcel(Parcel::Closed);   // it jumps
      continue;
    }
    open = at.x >= 120;
    return true;
  }
  return false;
}

bool choose(bool& back) {
  title("Who is inside?");
  for (int i = 0; i < ANIMALS; i++) drawTile((Animal)i, false);
  button(LEFT, BOTTOM - 4, 224, 34, "Back");
  Page page(PATIENCE);
  for (board::Point at; page.next(at, false);) {
    if (at.x < 0 || at.y < TOP) continue;
    if ((back = at.y >= BOTTOM - 8)) return true;
    const int row = (at.y - TOP) / (TALL + GAP);
    if (row > 1) continue;
    who = (Animal)(row * 2 + (at.x >= 120));
    drawTile(who, true);
    say(Sound::Chirp);
    board::wait(200);
    return true;
  }
  return false;
}

void greet(int part, bool first) {
  static const char* const TIPS[] = {"Stroke me any time. I'm fine alone, too", "Swipe sideways to see my other rooms", "Swipe down from the top for settings"};
  const std::string hello = chosenName.empty() ? "Hello! Nice to meet you" : "Hello! I'm " + chosenName;
  char above[24];
  snprintf(above, sizeof(above), "Good to know, %d of 3", part);
  drawCard(part ? TIPS[part - 1] : hello, part ? above : animal == Animal::Owl ? "It's an owl!" : (std::string("It's a ") + animalName(animal) + "!").c_str(), "Skip", part < 3 ? "Next" : "Done");
  if (!first) {
    g().fillRect(0, BUTTONS, 240, 36, PAPER);
    button(8, BUTTONS, 224, 36, "Hello!");
  }
  drawScene(true);
}

void sayHello(bool first) {
  card = INTRO_CARD;
  mood.show(Mood::Happy, world.now, 2 * MINUTE);
  room = Room::Living;
  placePet(10);
  showParcel(Parcel::Open);
  celebrate(world.now);
  say(Sound::Tada);
  board::log("hello from %s", petName().c_str());
  int part = 0;
  greet(part, first);
  Page page;
  for (board::Point at; page.next(at, true);) {
    if (at.y < BUTTONS - 6) continue;
    if (!first || at.x < 120 || part == 3) break;
    if (part++ == 0) showParcel(Parcel::None);
    greet(part, first);
    if (part == 1) perform(Trick::Wave);
    if (part == 2) mood.show(Mood::Content, world.now, 2 * MINUTE);   // with its eyes open
    if (part >= 2) lookToward(part == 2, part == 2 ? 0 : -1, 5000);
  }
  showParcel(Parcel::None);
  mood.show(Mood::Happy, world.now, 2 * MINUTE);
}

}  // namespace

Named askName(Animal a, std::string& name) {
  const std::string before = name;
  Named answer = Named::Nobody;
  auto showName = [&] {
    g().fillRoundRect(94, 30, 138, 34, 7, 0xFFFFFF);
    g().drawRoundRect(94, 30, 138, 34, 7, SOFT);
    g().setFont(&fonts::DejaVu18);
    g().setTextDatum(textdatum_t::middle_left);
    g().setTextColor(INK);
    if (g().textWidth(name.c_str()) > 120) g().setFont(&fonts::DejaVu12);
    g().drawString(name.c_str(), 102, 48);
    g().fillRect(103 + g().textWidth(name.c_str()), 38, 2, 18, BUTTON);
    button(124, BOTTOM, 108, 32, name.empty() ? "Later" : "Done");
  };
  g().fillScreen(PAPER);
  drawPortrait(a, 6, 4);
  words("My name is", 96, 10, SOFT);
  button(94, 70, 138, 26, "Surprise me");
  for (int i = 0; i < 28; i++) {
    const int x = i < 27 ? i % 6 * KEY_W : 160, w = i < 26 ? KEY_W : 80, y = KEYS + (i < 26 ? i / 6 : 4) * KEY_H;
    g().fillRoundRect((i == 26 ? 80 : x) + 2, y + 2, w - 4, KEY_H - 4, 6, KEY);
    g().setFont(i < 26 ? &fonts::DejaVu18 : &fonts::DejaVu12);
    g().setTextDatum(textdatum_t::middle_center);
    g().setTextColor(INK);
    const char letter[2] = {(char)('A' + i), 0};
    g().drawString(i < 26 ? letter : i == 26 ? "Space" : "Delete", (i == 26 ? 80 : x) + w / 2, y + KEY_H / 2);
  }
  button(8, BOTTOM, 108, 32, "Back");
  showName();
  Page page(PATIENCE);
  int idea = randomBelow(4);
  for (board::Point at; page.next(at, false);) {
    if (at.x < 0) continue;
    if (at.y >= BOTTOM - 4) {
      answer = at.x < 120 ? Named::Back : Named::Yes;
      break;
    }
    if (at.y >= 66 && at.y < KEYS - 2) {
      if (at.x < 90) continue;
      name = IDEAS[(int)a][idea++ % 4];
    } else if (at.y >= KEYS) {
      const int row = (at.y - KEYS) / KEY_H, column = at.x / KEY_W, key = row * 6 + column;
      if (row > 4) continue;
      if (row == 4 && column >= 4) {
        if (!name.empty()) name.pop_back();
      } else if (name.size() < LONGEST_NAME) {
        const bool fresh = name.empty() || name.back() == ' ';   // a capital
        if (row == 4 && column >= 2) name += fresh ? "" : " ";
        else name += (char)((fresh ? 'A' : 'a') + key);
      }
    } else {
      continue;
    }
    say(Sound::Boop);
    showName();
  }
  name = answer == Named::Yes ? cleanName(name) : before;
  return answer;
}

bool introduce(Intro from) {
  const bool first = petsHere() == 0;
  if (from == Intro::Hello) return sayHello(false), true;
  if (!interrupted) step = Step::Parcel, called.clear();
  interrupted = false;
  room = Room::Living;
  board::log("a parcel comes");
  bool answered = true, done = false;
  Named named;
  while (answered && !done) {
    bool yes = false;
    switch (step) {
      case Step::Parcel:
        answered = openParcel(yes);
        if (answered && !yes) done = true;
        if (yes) step = Step::Choose;
        break;
      case Step::Choose:
        answered = choose(yes);
        if (answered) step = yes ? Step::Parcel : Step::Name;
        break;
      case Step::Name:
        named = askName(who, called);
        if (named == Named::Yes) {
          showBelow("Here it comes", "One moment");   // its drawings may have to go on the memory card first
          g().fillRect(0, BUTTONS, 240, 36, PAPER);
          drawScene(true);
          adopt(who, called);
          sayHello(first);
          step = Step::Parcel;
          return true;
        }
        answered = named == Named::Back;
        if (answered) step = Step::Choose;
        break;
    }
  }
  showParcel(Parcel::None);
  interrupted = board::link().passkey;
  return done;
}

}  // namespace pet
