// Who lives here: up to three pets, behind the button with the pet's name in the settings.
#include "pets.h"

#include <stdio.h>

#include "../board.h"
#include "control.h"
#include "hop.h"
#include "intro.h"
#include "pages.h"
#include "scene.h"
#include "ui.h"

namespace pet {
namespace {

constexpr int TOP = 38, ROW = 84, DONE = 290;
constexpr uint32_t TILE = 0xF8E4C6;
constexpr int LEFT_BUTTON = 94, RIGHT_BUTTON = 162, WIDE = 64;

void small(int x, int y, const char* label) { button(x, y, WIDE, 28, label); }

void drawRow(int i, const Resident& r, bool addHere) {
  const int y = TOP + i * ROW;
  if (!r.here) {
    if (!addHere) return;
    g().drawRoundRect(8, y, 224, ROW - 4, 10, SOFT);
    return line("+ New pet", y + ROW / 2 - 2);
  }
  g().fillRoundRect(8, y, 224, ROW - 4, 10, r.out ? BUTTON : TILE);
  if (r.out) g().fillRoundRect(11, y + 3, 218, ROW - 10, 8, TILE);
  drawPortrait(r.animal, 10, y);
  const std::string name = r.name.empty() ? UNNAMED : r.name;
  g().setFont(&fonts::DejaVu18);
  g().setTextDatum(textdatum_t::top_left);
  g().setTextColor(INK);
  if (g().textWidth(name.c_str()) > 132) g().setFont(&fonts::DejaVu12);
  g().drawString(name.c_str(), LEFT_BUTTON, y + 9);
  char days[32];
  if (r.days <= 1) snprintf(days, sizeof(days), "New here");
  else snprintf(days, sizeof(days), "%d days together", r.days);
  words(days, LEFT_BUTTON, y + 29, SOFT);
  small(LEFT_BUTTON, y + 46, r.out ? "Rename" : "Call");
  small(RIGHT_BUTTON, y + 46, "Remove");
}

void drawPets() {
  g().startWrite();
  title("Pets");
  bool adds = true;
  for (int i = 0; i < MOST_PETS; i++) {
    const Resident r = residentAt(i);
    drawRow(i, r, adds);
    adds &= r.here;   // one place for a new one is enough
  }
  if (petsHere() == MOST_PETS) words("Three is a full house", 88, 16, SOFT);
  button(8, DONE, 108, 26, "Start fresh");
  button(124, DONE, 108, 26, "Done");
  g().endWrite();
}

bool sure(const Resident& r) {
  const std::string name = r.name.empty() ? UNNAMED : r.name;
  g().fillScreen(PAPER);
  drawPortrait(r.animal, 80, 40);
  g().setFont(&fonts::DejaVu18);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(INK);
  g().drawString(("Remove " + name + "?").c_str(), 120, 150);
  line("Its name, days, tricks and", 182);
  line("clothes go for good.", 200);
  line("Tasks and reminders stay.", 224);
  twoButtons("Keep", "Remove");
  PageWait wait;
  for (board::Point at; wait.touch(at);)
    if (at.y >= BUTTONS - 6) return at.x >= 120;
  return false;
}

// Asks twice, with the buttons the other way round, so that two quick taps can't do it.
bool sureToStartFresh() {
  for (bool again : {false, true}) {
    g().fillScreen(PAPER);
    g().setFont(&fonts::DejaVu18);
    g().setTextDatum(textdatum_t::middle_center);
    g().setTextColor(INK);
    g().drawString(again ? "Really everything?" : "Start fresh?", 120, 60);
    if (again) {
      line("There is no way back.", 104);
    } else {
      line("All pets, tasks, reminders", 100);
      line("and drawings go for good.", 118);
      line("So do the settings, the Wi-Fi", 146);
      line("password and the pairings.", 164);
      line("Then a new parcel arrives.", 192);
    }
    if (again) twoButtons("Clear it all", "Keep it");
    else twoButtons("Keep it", "Start fresh");
    bool yes = false;
    PageWait wait;
    for (board::Point at; wait.touch(at);) {
      if (at.y < BUTTONS - 6) continue;
      yes = (at.x >= 120) != again;
      break;
    }
    if (!yes) return false;
  }
  return true;
}

std::string everyone() {   // to notice when the web page changes something
  std::string all;
  for (int i = 0; i < MOST_PETS; i++) {
    const Resident r = residentAt(i);
    all += r.here ? r.out ? "*" : "-" : ".";
    all += r.name;
  }
  return all;
}

}  // namespace

void startFresh() {
  board::log("starts fresh");
  releaseCursor();
  if (control.active()) control.stop();
  board::led(0, 0, 0);
  g().fillScreen(PAPER);
  line("Just a moment...", 160);
  board::send("{\"fresh\":true}");   // so that the page doesn't wait for its return
  board::startFresh();
}

bool showPets() {
  drawPets();
  std::string shown = everyone();
  PageWait wait;
  for (board::Point at; wait.touch(at, 100);) {
    answerPages();
    if (introWanted != Intro::None) return true;
    if (at.x < 0) {
      if (everyone() != shown) drawPets(), shown = everyone();
      continue;
    }
    if (at.y >= DONE - 4) {
      if (at.x >= 120) break;
      if (sureToStartFresh()) startFresh();
      drawPets();
      wait = PageWait();
      continue;
    }
    const int i = (at.y - TOP) / ROW;
    if (at.y < TOP || i >= MOST_PETS) continue;
    const Resident r = residentAt(i);
    const bool below = (at.y - TOP) % ROW >= 42;
    if (!r.here) {
      if (i && !residentAt(i - 1).here) continue;
      introWanted = Intro::Parcel;   // on the way out
      return true;
    }
    if (below && at.x >= RIGHT_BUTTON - 2) {
      if (sure(r)) sendOff(i);
      if (introWanted != Intro::None) return true;
    } else if (!r.out) {
      callPet(i);
      return true;   // to see it
    } else if (below && at.x >= LEFT_BUTTON - 4) {
      std::string name = r.name;
      if (askName(r.animal, name) == Named::Yes && !name.empty()) setName(name);
    } else {
      continue;
    }
    drawPets();
    shown = everyone();
    wait = PageWait();
  }
  return false;
}

}  // namespace pet
