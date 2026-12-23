#include "pages.h"

#include <stdio.h>

#include "../board.h"
#include "helper.h"
#include "scene.h"
#include "sounds.h"
#include "ui.h"

namespace pet {
namespace {

constexpr int CARD_TOP = CARD_ROWS * 4;

// ---------------------------------------------------------------- the card the pet stands on

void drawCard(const std::string& text, const char* above, const char* left, const char* right = "Done") {
  g().fillRect(0, CARD_TOP, 240, 320 - CARD_TOP, PAPER);
  g().fillRect(0, CARD_TOP, 240, 4, INK);
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::top_center);
  g().setTextColor(SOFT);
  g().drawString(above, 120, CARD_TOP + 9);
  std::string lines[3];
  g().setFont(&fonts::DejaVu18);
  int height = 22, count = wrap(text, 220, lines, 2);
  if (count > 2) {
    g().setFont(&fonts::DejaVu12);
    height = 16;
    count = wrap(text, 224, lines, 3);
    if (count > 3) count = 3;
  }
  g().setTextColor(INK);
  for (int i = 0; i < count; i++) g().drawString(lines[i].c_str(), 120, CARD_TOP + 28 + (48 - count * height) / 2 + i * height);
  twoButtons(left, right);
}

void showCard(const Reminder* r) {
  if (card == TIMER_CARD) {
    board::log("timer finished");
    announce(Sound::Timer);
    return drawCard("Time's up!", "Timer", "5 more");
  }
  if (card == FOCUS_CARD) {
    char text[40];
    snprintf(text, sizeof(text), "%d minutes of focus", focusMinutes);
    return drawCard("Well done!", text, "5 min break");
  }
  if (card <= STRETCH_CARD) {
    static const char* const PARTS[STRETCHES] = {"Stand up and reach for the ceiling", "Roll your shoulders, nice and slowly", "Look at something far away", "Take three slow breaths"};
    int part = STRETCH_CARD - card;
    char text[48];
    snprintf(text, sizeof(text), "Stretch, %d of %d", part + 1, STRETCHES);
    return drawCard(PARTS[part], text, "Stop", part + 1 < STRETCHES ? "Next" : "Done");
  }
  if (card == QUESTION_CARD) {
    std::string thing = giftName((Gift)found);
    board::log("question about the %s", thing.c_str());
    return drawCard(isToy((Gift)found) ? "Shall we play?" : "Shall I wear it?", ("I found a " + thing).c_str(), "No", "Yes");
  }
  char when[8];
  int minutes = r->at % 86400 / 60;
  snprintf(when, sizeof(when), "%02d:%02d", minutes / 60 % 24, minutes % 60);
  board::log("reminder: %s", r->text.c_str());
  drawCard(r->text, when, "Later");
}

// An important reminder that has waited 3 minutes knocks on the glass, at most 3 times.
void knock(const Reminder* r, int64_t t) {
  static int64_t since = 0;
  static int knocks = 0;
  if (!r || !r->important) return;
  int64_t waited = reminders.dueSince(t);
  if (t - waited != since) {
    since = t - waited;
    knocks = 0;
  }
  if (knocks >= 3 || waited < 180 * (knocks + 1)) return;
  knocks++;
  announce(Sound::Knock);
}

void answerQuestion(bool yes) {
  board::log("answer: %s", yes ? "yes" : "no");
  Gift g = (Gift)found;
  found = -1;
  askedAt = 0;
  if (!yes) return mood.calm(world.now);
  mood.praise(world.now);
  if (isToy(g)) {
    playWith(g == Gift::Plane ? Toy::Plane : Toy::StarBall);
    walkIn(Room::Playroom, 1);
  } else {
    wear(g == Gift::Scarf ? Outfit::Scarf : g == Gift::Hat ? Outfit::Hat : Outfit::Crown);
  }
}

void answerTimer(bool done) {
  if (done) timer.stop();
  else timer.add(world.now, 5 * MINUTE);
  board::log(done ? "timer done" : "timer goes on for 5 minutes");
}

void answerReminder(bool done, int64_t t) {
  if (done) {
    reminders.done(t);
    static int64_t day = 0;
    static int doneToday = 0;
    if (day != t / 86400) doneToday = 0;
    day = t / 86400;
    doneToday++;
    bool more = !reminders.all().empty() && reminders.all()[0].at < (day + 1) * 86400;
    board::log("reminder done");
    gotSomethingDone(doneToday > 1 && !more);
  } else {
    reminders.snooze(t);
    board::log("reminder again in 10 minutes");
  }
  remindersChanged();
}

// During a focus session, as in quiet hours, only important reminders come through.
bool holdBack() { return isQuiet(world) || focusing(); }

void answerFocus(bool done) {
  endFocus();
  if (done) return board::log("focus noted");
  timer.start(world.now, 5 * MINUTE);
  board::log("a break of 5 minutes");
}

}  // namespace

uint8_t pageLight() {   // light enough to read, even at night or on battery
  int v = 255 * lightLimit(world, mood.phase(), settings) / 100;
  return v < 20 ? 20 : v;
}

void remindersChanged() {
  board::saveText("reminders", reminders.save());
  tellPages = true;
}

bool asking() {
  int64_t t = board::localTime();
  return timer.rang(world.now) || focus.rang(world.now) || (t >= REAL_DATE && reminders.due(t, holdBack()));
}

bool cardWaiting() {
  int64_t t = board::localTime();
  if (timer.rang(world.now) || focus.rang(world.now)) return true;
  if (t < REAL_DATE) return false;
  bool quiet = holdBack();
  reminders.track(t, quiet);
  return reminders.due(t, quiet) && reminders.dueSince(t) >= 60;
}

bool remind() {
  int64_t t = board::localTime();
  bool quiet = holdBack();
  if (t < REAL_DATE) t = 0;
  reminders.track(t, quiet);
  const Reminder* r = t ? reminders.due(t, quiet) : nullptr;
  knock(r, t);
  // The pet acts it out for a minute first, unless it is away and nobody would see.
  int wanted = r && (card == r->id || finger.pressed || away() || reminders.dueSince(t) >= 60) ? r->id : 0;
  if (!wanted && askedAt) {   // an ignored question disappears
    if (world.now - askedAt < MINUTE) {
      wanted = QUESTION_CARD;
    } else {
      askedAt = 0;
      found = -1;
      mood.calm(world.now);
    }
  }
  if (!wanted && stretching) wanted = STRETCH_CARD - (stretching - 1);
  if (focus.rang(world.now)) wanted = FOCUS_CARD;
  if (timer.rang(world.now)) wanted = TIMER_CARD;
  if (wanted != card) {
    bool was = card;
    card = wanted;
    tellPages = true;
    if (card) showCard(r);
    if (bool(card) != was) drawScene(true);
    return finger.pressed;
  }
  if (!card || !finger.pressed || finger.at.y < BUTTONS - 6) return false;
  if (!screenOn) return true;
  bool done = finger.at.x >= 120;
  if (card == TIMER_CARD) answerTimer(done);
  else if (card == QUESTION_CARD) answerQuestion(done);
  else if (card == FOCUS_CARD) answerFocus(done);
  else if (card <= STRETCH_CARD) done ? nextStretch(world.now) : stopStretch();
  else answerReminder(done, t);
  return true;
}

// ---------------------------------------------------------------- pages

void showPasskey() {
  uint32_t shown = 0;
  board::log("pairing");
  while (uint32_t code = board::link().passkey) {
    if (code != shown) {
      shown = code;
      char text[12];
      snprintf(text, sizeof(text), "%03u %03u", (unsigned)(code / 1000 % 1000), (unsigned)(code % 1000));
      g().fillScreen(PAPER);
      g().setTextDatum(textdatum_t::middle_center);
      g().setTextColor(INK);
      g().setFont(&fonts::DejaVu18);
      g().drawString("Pairing code", 120, 90);
      g().setFont(&fonts::DejaVu40);
      g().drawString(text, 120, 150);
      g().setFont(&fonts::DejaVu12);
      g().setTextColor(SOFT);
      g().drawString("Type this on the computer", 120, 205);
      g().drawString("that wants to pair.", 120, 223);
      g().drawString("Not you? Just ignore it.", 120, 262);
    }
    board::backlight(25 + 230 * settings.brightness / 100);
    board::wait(20);
  }
}

// What the pet has when unwell, and the medicine.
void showFault() {
  g().fillScreen(PAPER);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(INK);
  g().setFont(&fonts::DejaVu18);
  g().drawString("Feeling a bit off", 120, 70);
  g().setFont(&fonts::DejaVu12);
  const char* const LINES[] = {"The memory card can't be", "read, so these are my", "spare pictures.", "", "Push the card in, then give", "medicine to try again."};
  for (int i = 0; i < 6; i++) g().drawString(LINES[i], 120, 116 + i * 18);
  twoButtons("Not now", "Medicine");
  PageWait page;
  board::Point p;
  while (page.touch(p)) {
    if (p.y < BUTTONS - 6) continue;
    if (p.x < 120) {
      cardFault = false;   // until the next start
      return;
    }
    board::retryCard();
    installArt();
    board::log("medicine %s", cardFault ? "didn't help" : "helped");
    return;
  }
}

void showTasks() {
  constexpr int TOP = 46, ROW = 44;
  auto drawRow = [&](int i) {
    const Task& t = tasks.all()[i];
    int y = TOP + i * ROW;
    g().fillRect(0, y, 240, ROW, PAPER);
    g().drawRoundRect(14, y + 9, 24, 24, 5, INK);
    g().drawRoundRect(15, y + 10, 22, 22, 4, INK);
    if (t.done) g().fillRoundRect(19, y + 14, 14, 14, 3, BUTTON);
    std::string lines[2];
    g().setFont(&fonts::DejaVu12);
    g().setTextDatum(textdatum_t::middle_left);
    g().setTextColor(t.done ? SOFT : INK);
    int count = wrap(t.text, 180, lines, 2);
    if (count > 2) count = 2;
    for (int j = 0; j < count; j++) g().drawString(lines[j].c_str(), 50, y + 22 + (2 * j - count + 1) * 8);
  };
  title("Today");
  int count = tasks.all().size();
  for (int i = 0; i < count; i++) drawRow(i);
  if (!count) {
    g().setFont(&fonts::DejaVu12);
    g().drawString("Nothing here. Add tasks", 14, 60);
    g().drawString("on the web page.", 14, 78);
  }
  button(12, 280, 216, 34, "Close");
  PageWait page;
  board::Point p;
  while (page.touch(p)) {
    if (p.y >= 274) return;
    int i = (p.y - TOP) / ROW;
    if (p.y < TOP || i >= count) continue;
    const Task t = tasks.all()[i];
    markTask(t.id, !t.done);
    drawRow(i);
  }
}

namespace {

constexpr int CHOICES[2][6] = {{1, 5, 10, 15, 25, 45}, {15, 25, 45, 60, 0, 0}};   // in minutes, for the timer and for focus

void drawTimerPage(bool focusTab, bool running) {
  static const char* const NAMES[] = {"Timer", "Focus"};
  static const int ENDS[] = {120, 240};
  g().fillScreen(PAPER);
  tabs(NAMES, ENDS, 2, focusTab);
  button(12, 280, 216, 34, "Close");
  if (running) {
    button(12, 190, 104, 40, "5 more");
    button(124, 190, 104, 40, focusTab ? "End" : "Stop");
    if (focusTab) line(named(" is working too.", "Working beside you.").c_str(), 160);
    return;
  }
  for (int i = 0; i < 6 && CHOICES[focusTab][i]; i++) {
    char label[12];
    snprintf(label, sizeof(label), "%d min", CHOICES[focusTab][i]);
    button(12 + i % 2 * 112, 56 + i / 2 * 66, 104, 56, label);
  }
  if (!focusTab) return;
  line("I work beside you, and only", 195);
  line("important reminders show.", 211);
  button(12, 230, 216, 34, settings.signs ? "Break and bed signs: on" : "Break and bed signs: off");
}

}  // namespace

void showTimer() {
  bool focusTab = focusing();
  Countdown* clock = focusTab ? &focus : &timer;
  bool running = clock->set();
  drawTimerPage(focusTab, running);
  PageWait page;
  board::Point p;
  unsigned shown = ~0u;
  for (;;) {
    world.now = board::now();
    if (running) {
      unsigned left = (clock->left(world.now) + 999) / 1000;
      if (left == 0) return;   // the card takes over
      if (left != shown) {
        char text[8];
        snprintf(text, sizeof(text), "%02u:%02u", left / 60 % 100, left % 60);
        g().setFont(&fonts::DejaVu40);
        g().setTextDatum(textdatum_t::middle_center);
        g().setTextColor(INK, PAPER);
        g().setTextPadding(200);
        g().drawString(text, 120, 110);
        g().setTextPadding(0);
        g().setTextColor(INK);
        shown = left;
      }
    }
    if (!page.touch(p, 200)) return;
    if (p.x < 0) continue;
    if (p.y >= 274) return;
    if (p.y < 40) {
      if ((p.x >= 120) == focusTab) continue;
      focusTab = !focusTab;
      clock = focusTab ? &focus : &timer;
      running = clock->set();
      shown = ~0u;
      drawTimerPage(focusTab, running);
    } else if (running) {
      if (p.y < 184 || p.y > 236) continue;
      if (p.x >= 120) {
        if (focusTab) return endFocus();
        timer.stop();
        board::log("timer stopped");
        return;
      }
      if (clock->left(world.now) >= 90 * MINUTE) continue;
      clock->add(world.now, 5 * MINUTE);
      if (focusTab) focusMinutes += 5;
      tellPages = true;
    } else if (focusTab && p.y >= 226) {
      const Settings before = settings;
      settings.signs = !settings.signs;
      saveSettings(settings, before);
      board::log("signs %s", settings.signs ? "on" : "off");
      tellPages = true;
      drawTimerPage(focusTab, running);
    } else if (p.y >= 56 && p.y < 254) {
      int minutes = CHOICES[focusTab][(p.y - 56) / 66 * 2 + (p.x >= 120)];
      if (!minutes) continue;
      if (focusTab) return startFocus(minutes);
      timer.start(world.now, minutes * MINUTE);
      board::log("timer set for %d minutes", minutes);
      return;
    }
  }
}

void showNightLight() {
  g().fillScreen(TFT_WHITE);
  while (finger.down) {   // the hold that opened it
    board::wait(10);
    finger.poll();
  }
  uint32_t opened = board::now();
  while (board::now() - opened < 30 * MINUTE && !board::link().passkey) {
    board::backlight(255 * settings.brightness / 100);
    board::wait(10);
    finger.poll();
    boot.poll();
    if (finger.pressed || boot.pressed) return;
  }
}

}  // namespace pet
