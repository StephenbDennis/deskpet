// Phase 1 board test: checks each part of the pet's body, then shows the pet.
// BOOT skips a check, so the test can be finished even if touch doesn't work.
#include "boardtest.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../board.h"
#include "../canvas.h"
#include "../deskpet_art.h"
#include "../input.h"

using board::Point;

Result results[CHECKS] = {
    {"Touch", State::Untested, ""},        {"Colours", State::Untested, ""}, {"LED", State::Untested, ""},
    {"Brightness", State::Untested, ""},   {"Light sensor", State::Untested, ""}, {"SD card", State::Untested, ""},
    {"BOOT button", State::Untested, ""},  {"Drawing speed", State::Untested, ""},
};

namespace {

constexpr uint32_t PAPER = 0xFDF3E3, INK = 0x3A261C, SOFT = 0x8A6A52, BUTTON = 0xF0A63C, GOOD = 0x3F8A50, BAD = 0xC0392B;
constexpr int TICK_MS = 10;
constexpr int BUTTON_Y = 262, BUTTON_H = 48;

void finish(Check c, State s, const char* format = "", ...) {
  va_list args;
  va_start(args, format);
  vsnprintf(results[c].note, sizeof(results[c].note), format, args);
  va_end(args);
  results[c].state = s;
  const char* word = s == State::Ok ? "ok" : s == State::Problem ? "PROBLEM" : "skipped";
  board::log("CHECK %s: %s %s", results[c].name, word, results[c].note);
}

// ---------------------------------------------------------------- input

Finger finger;
BootButton boot;

void tick() {
  board::wait(TICK_MS);
  finger.poll();
  boot.poll();
}

// ---------------------------------------------------------------- drawing

lgfx::LGFXBase& g() { return board::screen(); }

// Draws text wrapped to the page and returns the y below it.
int paragraph(int y, const char* text, uint32_t colour = INK) {
  constexpr int LEFT = 14, WIDTH = 212, LINE = 19;
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::top_left);
  g().setTextColor(colour);
  char line[64] = "";
  while (*text) {
    size_t n = strcspn(text, " "), used = strlen(line);
    if (n > sizeof(line) - 2) n = sizeof(line) - 2;   // no word here is that long
    char longer[2 * sizeof(line)];
    memcpy(longer, line, used);
    if (used) longer[used++] = ' ';
    memcpy(longer + used, text, n);
    longer[used + n] = 0;
    if (*line && (used + n >= sizeof(line) || g().textWidth(longer) > WIDTH)) {
      g().drawString(line, LEFT, y);
      y += LINE;
      memcpy(line, text, n);
      line[n] = 0;
    } else {
      memcpy(line, longer, used + n + 1);
    }
    text += n;
    if (*text) text++;
  }
  g().drawString(line, LEFT, y);
  return y + LINE;
}

void page(Check c, const char* title) {
  g().fillScreen(PAPER);
  g().setFont(&fonts::DejaVu18);
  g().setTextDatum(textdatum_t::top_left);
  g().setTextColor(INK);
  g().drawString(title, 14, 12);
  if (c < SPEED) {   // the speed check has no page of its own
    char step[24];
    snprintf(step, sizeof(step), "%d of %d", c + 1, (int)SPEED);
    g().setFont(&fonts::DejaVu12);
    g().setTextDatum(textdatum_t::top_right);
    g().setTextColor(SOFT);
    g().drawString(step, 228, 16);
  }
}

void button(int x, int w, const char* label) {
  g().fillRoundRect(x, BUTTON_Y, w, BUTTON_H, 8, BUTTON);
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(INK);
  g().drawString(label, x + w / 2, BUTTON_Y + BUTTON_H / 2);
}

enum Answer { LEFT_BUTTON, RIGHT_BUTTON, SKIP };

// Shows two buttons and waits. `each` runs every tick with the time so far.
template <typename F>
Answer choose(const char* left, const char* right, F each) {
  button(12, 104, left);
  button(124, 104, right);
  uint32_t start = board::now();
  for (;;) {
    tick();
    if (boot.pressed) return SKIP;
    if (finger.pressed && finger.at.y >= BUTTON_Y - 6) return finger.at.x < 120 ? LEFT_BUTTON : RIGHT_BUTTON;
    each(board::now() - start);
  }
}

Answer choose(const char* left, const char* right) {
  return choose(left, right, [](uint32_t) {});
}

void record(Check c, Answer a, const char* okNote = "", const char* badNote = "") {
  if (a == SKIP) finish(c, State::Skipped);
  else if (a == LEFT_BUTTON) finish(c, State::Ok, "%s", okNote);
  else finish(c, State::Problem, "%s", badNote);
}

// ---------------------------------------------------------------- checks

void waitForNext() {
  button(12, 216, "Next");
  do tick(); while (!boot.pressed && !(finger.pressed && finger.at.y >= BUTTON_Y - 6));
}

void waitForBoot() {
  do tick(); while (!boot.pressed);
}

void checkTouch() {
  page(TOUCH, "Touch");
  if (!board::touchFound()) {
    int y = paragraph(50, "The touch chip did not answer.", BAD);
    y = paragraph(y + 8, "If the board came with a stylus, it is the other version of this board and needs different touch code.");
    paragraph(y + 8, "Press BOOT on the back to go on.");
    waitForBoot();
    finish(TOUCH, State::Problem, "chip not found");
    return;
  }

  const Point targets[] = {{28, 70}, {212, 70}, {212, 292}, {28, 292}};
  paragraph(130, "Tap each circle as it appears.");
  int worst = 0;
  for (const Point& t : targets) {
    g().fillCircle(t.x, t.y, 13, BUTTON);
    g().fillCircle(t.x, t.y, 4, INK);
    for (int tries = 0;;) {
      tick();
      if (boot.pressed) return finish(TOUCH, State::Skipped);
      if (!finger.pressed) continue;
      int off = abs(finger.at.x - t.x) > abs(finger.at.y - t.y) ? abs(finger.at.x - t.x) : abs(finger.at.y - t.y);
      board::log("touch target %d,%d read %d,%d", t.x, t.y, finger.at.x, finger.at.y);
      if (off <= 30) {
        if (off > worst) worst = off;
        break;
      }
      g().drawCircle(finger.at.x, finger.at.y, 5, BAD);   // where the chip thinks the finger is
      if (++tries == 3) return finish(TOUCH, State::Problem, "%d px off", off);
    }
    g().fillCircle(t.x, t.y, 13, GOOD);
  }

  page(TOUCH, "Touch");
  paragraph(46, "Now draw something. The line should stay under your finger.");
  button(12, 104, "It does");
  button(124, 104, "It's off");
  Point last = {0, 0};
  bool drawing = false;
  for (;;) {
    tick();
    if (boot.pressed) return finish(TOUCH, State::Skipped);
    if (finger.pressed) {
      if (finger.at.y >= BUTTON_Y - 6)
        return record(TOUCH, finger.at.x < 120 ? LEFT_BUTTON : RIGHT_BUTTON, "", "line is off");
      drawing = true;
      last = finger.at;
    }
    if (finger.released) drawing = false;
    if (!drawing || !finger.down) continue;
    int dx = finger.at.x - last.x, dy = finger.at.y - last.y;
    int steps = 1 + (abs(dx) > abs(dy) ? abs(dx) : abs(dy)) / 2;
    for (int i = 0; i <= steps; i++) {
      int x = last.x + dx * i / steps, y = last.y + dy * i / steps;
      if (y > 92 && y < BUTTON_Y - 10) g().fillCircle(x, y, 3, GOOD);
    }
    last = finger.at;
  }
}

void checkColours() {
  const struct {
    const char* word;
    uint32_t fill, text;
  } swatches[] = {{"RED", 0xFF0000, 0xFFFFFF},   {"GREEN", 0x00B000, 0xFFFFFF}, {"BLUE", 0x0000FF, 0xFFFFFF},
                  {"YELLOW", 0xFFFF00, 0x000000}, {"BLACK", 0x000000, 0xFFFFFF}, {"WHITE", 0xFFFFFF, 0x000000}};
  // Boards sold under this name differ, so a "no" tries the next setting.
  for (int i = 0; i < 4; i++) {
    bool invert = i & 1, rgb = i & 2;
    board::panelColours(invert, rgb);
    page(COLOURS, "Colours");
    for (int s = 0; s < 6; s++) {
      int x = 14 + (s % 2) * 108, y = 44 + (s / 2) * 56;
      g().fillRect(x, y, 104, 52, swatches[s].fill);
      g().drawRect(x, y, 104, 52, INK);
      g().setFont(&fonts::DejaVu12);
      g().setTextDatum(textdatum_t::middle_center);
      g().setTextColor(swatches[s].text);
      g().drawString(swatches[s].word, x + 52, y + 26);
    }
    paragraph(218, "Does each word match its colour?");
    Answer a = choose("Yes", "No");
    if (a == RIGHT_BUTTON) continue;
    if (a == SKIP) board::panelColours(false, false);
    return record(COLOURS, a, i == 0 ? "as expected" : i == 1 ? "invert" : i == 2 ? "RGB" : "invert + RGB");
  }
  board::panelColours(false, false);
  finish(COLOURS, State::Problem, "no setting matched");
}

void checkLed() {
  const struct {
    const char* name;
    uint8_t r, g, b;
    uint32_t colour;
  } steps[] = {{"RED", 90, 0, 0, 0xD03030}, {"GREEN", 0, 90, 0, 0x3F8A50}, {"BLUE", 0, 0, 90, 0x3050C8}};
  Answer a = LEFT_BUTTON;
  const char* wrong = "";
  for (auto& s : steps) {
    page(LED, "LED");
    paragraph(50, "Look at the small light on the board. It should be:");
    g().setFont(&fonts::DejaVu24);
    g().setTextDatum(textdatum_t::middle_center);
    g().setTextColor(s.colour);
    g().drawString(s.name, 120, 150);
    board::led(s.r, s.g, s.b);
    a = choose("Yes", "No");
    if (a != LEFT_BUTTON) {
      wrong = s.name;
      break;
    }
  }
  board::led(0, 0, 0);
  char note[24];
  snprintf(note, sizeof(note), "wrong at %s", wrong);
  record(LED, a, "", note);
}

void checkBrightness() {
  page(BRIGHTNESS, "Brightness");
  paragraph(50, "The screen fades down and back up, over and over.");
  paragraph(104, "Is the fade smooth, with no flicker?");
  Answer a = choose("Yes", "No", [](uint32_t ms) {
    int t = ms % 6000;
    int up = t < 3000 ? 3000 - t : t - 3000;          // 3000 to 0 and back
    board::backlight(10 + 245L * up / 3000 * up / 3000);  // squared, because eyes notice dim changes more
  });
  board::backlight(255);
  record(BRIGHTNESS, a, "", "not smooth");
}

void checkLight() {
  page(LIGHT, "Light sensor");
  paragraph(50, "Cover the tiny sensor on the front with a finger, then uncover it. The bar should move.");
  int low = 4095, high = 0;
  uint32_t drawn = 0;
  g().drawRect(13, 149, 214, 26, INK);
  Answer a = choose("It moves", "It doesn't", [&](uint32_t ms) {
    if (drawn && ms - drawn < 100) return;
    drawn = ms + 1;
    int v = board::lightSensor();
    if (v < low) low = v;
    if (v > high) high = v;
    int w = 212 * v / 4095;
    g().fillRect(14, 150, w, 24, BUTTON);
    g().fillRect(14 + w, 150, 212 - w, 24, PAPER);
    char text[48];
    snprintf(text, sizeof(text), "%d, range %d to %d", v, low, high);
    g().fillRect(14, 184, 212, 18, PAPER);
    paragraph(184, text, SOFT);
  });
  char range[24];
  snprintf(range, sizeof(range), "%d to %d", low, high);
  record(LIGHT, a, range, range);
}

void checkSdCard() {
  for (;;) {
    page(SD_CARD, "SD card");
    paragraph(50, "Checking the card...");
    board::SdReport r = board::checkSd();
    page(SD_CARD, "SD card");
    if (r.mounted && r.verified) {
      char text[96];
      snprintf(text, sizeof(text), "The card works. It holds %.1f GB and reads %u KB a second.", r.sizeMB / 1024.0, (unsigned)r.readKBs);
      paragraph(50, text);
      finish(SD_CARD, State::Ok, "%u KB/s", (unsigned)r.readKBs);
      waitForNext();
      return;
    }
    int y = paragraph(50, r.mounted ? "The card was found, but a test file did not read back correctly." : "No usable card found.", BAD);
    paragraph(y + 8, "Push a microSD card in. It must be formatted as FAT32, which cards over 32 GB usually are not.");
    Answer a = choose("Try again", "Skip");
    if (a == LEFT_BUTTON) continue;
    if (r.mounted) finish(SD_CARD, State::Problem, "bad read back");
    else finish(SD_CARD, State::Skipped, "no card");
    return;
  }
}

void checkBoot() {
  page(BOOT, "BOOT button");
  paragraph(50, "Press the button marked BOOT on the back. Later it will be the one-press stop.");
  button(12, 216, "Nothing happens");
  for (;;) {
    tick();
    if (boot.pressed) return finish(BOOT, State::Ok);
    if (finger.pressed && finger.at.y >= BUTTON_Y - 6) return finish(BOOT, State::Problem, "no press");
  }
}

Canvas canvas;

constexpr int PET_X = 4, PET_Y = 28;

int drawScene(const Picture& picture, int lift = 0, bool all = false) {
  canvas.draw(sheet_living_0, 0, 0);
  canvas.draw(picture, PET_X, PET_Y - lift);
  return canvas.show(g(), all);
}

void checkSpeed() {
  canvas.setPalette(deskpet_palette);
  uint32_t t0 = board::micros();
  drawScene(test_content, 0, true);
  uint32_t t1 = board::micros();
  for (int i = 0; i < 10; i++) drawScene(i % 2 ? test_content : test_happy, i % 2 ? 0 : 1);
  uint32_t t2 = board::micros();
  unsigned full = (t1 - t0) / 1000, move = (t2 - t1) / 10000;
  // 12 frames a second leaves 83 ms a frame; half of that is kept free for touch and Bluetooth.
  board::log("drawing: the pet moving %u ms, whole screen %u ms", move, full);
  finish(SPEED, move <= 41 ? State::Ok : State::Problem, "%u ms", move);
}

}  // namespace

void runChecks() {
  checkTouch();
  checkColours();
  checkLed();
  checkBrightness();
  checkLight();
  checkSdCard();
  checkBoot();
  checkSpeed();
}

bool showSummary() {
  page(CHECKS, "Results");
  g().setFont(&fonts::DejaVu12);
  for (int i = 0; i < CHECKS; i++) {
    const Result& r = results[i];
    uint32_t colour = r.state == State::Ok ? GOOD : r.state == State::Problem ? BAD : SOFT;
    int y = 48 + i * 26;
    g().fillCircle(20, y + 6, 5, colour);
    g().setTextDatum(textdatum_t::top_left);
    g().setTextColor(INK);
    g().drawString(r.name, 34, y);
    g().setTextDatum(textdatum_t::top_right);
    g().setTextColor(colour);
    g().drawString(*r.note ? r.note : r.state == State::Ok ? "ok" : r.state == State::Problem ? "problem" : "skipped", 228, y);
  }
  return choose("Meet the pet", "Test again") != RIGHT_BUTTON;
}

void meetPet() {
  enum Mood { CONTENT, HAPPY, LOVING, GRUMPY } mood = CONTENT;
  uint32_t moodEnds = 0, nextBlink = board::now() + 2000, firstPoke = 0;
  int stroked = 0, pokes = 0;
  bool touching = false, moved = false;   // a finger still down from the last page doesn't count
  Point last = {0, 0}, start = {0, 0};
  canvas.setPalette(deskpet_palette);
  drawScene(test_content, 0, true);

  board::log("pet appears");
  for (;;) {
    tick();
    if (boot.pressed) break;
    uint32_t now = board::now();
    auto feel = [&](Mood m, uint32_t ms) {
      if (m != mood) board::log("pet mood %d", m);
      mood = m;
      moodEnds = now + ms;
    };

    if (finger.pressed) {
      last = start = finger.at;
      stroked = 0;
      moved = false;
      touching = true;
    } else if (touching && finger.down) {
      stroked += abs(finger.at.x - last.x) + abs(finger.at.y - last.y);
      last = finger.at;
      if (abs(last.x - start.x) + abs(last.y - start.y) > 24) moved = true;
      if (moved && stroked > 900) feel(LOVING, 4000);
      else if (moved && stroked > 150 && mood != LOVING) feel(HAPPY, 3000);
    }
    if (touching && finger.released && !moved) {   // a poke
      if (pokes == 0 || now - firstPoke > 3000) {
        pokes = 0;
        firstPoke = now;
      }
      if (++pokes >= 5) {
        feel(GRUMPY, 6000);
        pokes = 0;
      }
    }
    if (mood != CONTENT && (int32_t)(now - moodEnds) >= 0) {
      mood = CONTENT;
      board::log("pet mood %d", mood);
    }

    switch (mood) {
      case CONTENT: {
        bool blink = (int32_t)(now - nextBlink) >= 0;
        if (blink && now - nextBlink > 140) nextBlink = now + 2500 + now % 2500;
        drawScene(blink ? test_blink : test_content);
        break;
      }
      case HAPPY: drawScene(test_happy, now / 250 % 2); break;
      case LOVING: drawScene(test_loving); break;
      case GRUMPY: drawScene(test_grumpy); break;
    }

    // The LED breathes slowly in the colour of the mood.
    int t = now % 4000, breath = t < 2000 ? t : 4000 - t;   // 0 to 2000 and back
    const uint8_t colours[][3] = {{0, 40, 8}, {50, 34, 0}, {60, 8, 24}, {30, 0, 0}};
    int level = mood == GRUMPY ? 1000 : 200 + breath * 9 / 10;
    const uint8_t* c = colours[mood];
    board::led(c[0] * level / 2000, c[1] * level / 2000, c[2] * level / 2000);
  }
  board::led(0, 0, 0);
  board::log("pet leaves");
}
