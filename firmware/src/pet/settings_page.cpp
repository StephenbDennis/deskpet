#include "settings_page.h"

#include <stdio.h>

#include "../board.h"
#include "pages.h"
#include "sounds.h"

namespace {

constexpr uint32_t PAPER = 0xFDF3E3, INK = 0x3A261C, SOFT = 0x8A6A52, BUTTON = 0xF0A63C;
constexpr uint32_t CLOSES_AFTER = 20000;
constexpr int TOP = 45, ROW = 32, TALL = 28;

enum Row { BRIGHTNESS, VOLUME, ACTIVITY, HOUR, MINUTE, LED_LIGHT, SAVER, ROWS };
const char* const NAMES[] = {"Brightness", "Sound", "Activity", "Hour", "Minute", "LED light", "Battery saver"};

lgfx::LGFXBase& g() { return board::screen(); }

void button(int x, int y, int w, int h, const char* label) {
  g().fillRoundRect(x, y, w, h, 7, BUTTON);
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(INK);
  g().drawString(label, x + w / 2, y + h / 2);
}

void drawValue(int row, const Settings& s) {
  char text[8] = "--";
  int clock = clockMinutes(), y = TOP + row * ROW;
  switch (row) {
    case BRIGHTNESS: snprintf(text, sizeof(text), "%d%%", s.brightness); break;
    case VOLUME: snprintf(text, sizeof(text), s.volume ? "%d%%" : "Off", s.volume); break;
    case ACTIVITY: snprintf(text, sizeof(text), "%d/10", s.activity); break;
    case HOUR: if (clock >= 0) snprintf(text, sizeof(text), "%02d", clock / 60 % 24); break;
    case MINUTE: if (clock >= 0) snprintf(text, sizeof(text), "%02d", clock % 60); break;
    case LED_LIGHT: return button(116, y, 112, TALL, s.led ? "On" : "Off");
    case SAVER: return button(116, y, 112, TALL, s.saver ? "On" : "Off");
  }
  g().fillRect(150, y, 44, TALL, PAPER);
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(INK);
  g().drawString(text, 172, y + TALL / 2);
}

void change(int row, int by, Settings& s) {
  if (row == BRIGHTNESS) {
    s.brightness += by * 10;
    if (s.brightness < 10) s.brightness = 10;
    if (s.brightness > 100) s.brightness = 100;
  } else if (row == VOLUME) {
    s.volume += by * 10;
    if (s.volume < 0) s.volume = 0;
    if (s.volume > 100) s.volume = 100;
    pet::tryOut(pet::Sound::Chirp);   // which also shows whether the speaker works
  } else if (row == ACTIVITY) {
    s.activity += by;
    if (s.activity < 0) s.activity = 0;
    if (s.activity > 10) s.activity = 10;
  } else if (row == LED_LIGHT) {
    s.led = !s.led;
  } else if (row == SAVER) {
    s.saver = !s.saver;
  } else {
    int clock = clockMinutes();
    if (clock < 0) clock = 12 * 60;   // the first press shows a time to adjust
    else if (row == HOUR) clock = (clock + by * 60 + 1440) % 1440;
    else clock = clock / 60 * 60 + (clock % 60 + by + 60) % 60;
    int64_t now = board::localTime(), day = now < 0 ? 0 : now / 86400;   // keeps the date if there is one
    board::setLocalTime(day * 86400 + clock * 60);
    drawValue(HOUR, s);
    drawValue(MINUTE, s);
    return;
  }
  drawValue(row, s);
}

}  // namespace

void loadSettings(Settings& s) {
  s.brightness = board::loadNumber("brightness", 100);
  s.volume = board::loadNumber("volume", s.volume);
  s.led = board::loadNumber("led", 1);
  s.saver = board::loadNumber("saver", 0);
  s.quietFrom = board::loadNumber("quietFrom", s.quietFrom);
  s.quietTo = board::loadNumber("quietTo", s.quietTo);
  s.alarm = board::loadNumber("alarm", s.alarm);
  s.activity = board::loadNumber("activity", s.activity);
  s.signs = board::loadNumber("signs", s.signs);
  s.half = board::loadNumber("half", s.half);
  s.birthday = board::loadNumber("birthday", 0);
  if (!validBirthday(s.birthday)) s.birthday = 0;
}

void saveSettings(const Settings& s, const Settings& before) {
  if (s.brightness != before.brightness) board::saveNumber("brightness", s.brightness);
  if (s.volume != before.volume) board::saveNumber("volume", s.volume);
  if (s.led != before.led) board::saveNumber("led", s.led);
  if (s.saver != before.saver) board::saveNumber("saver", s.saver);
  if (s.quietFrom != before.quietFrom) board::saveNumber("quietFrom", s.quietFrom);
  if (s.quietTo != before.quietTo) board::saveNumber("quietTo", s.quietTo);
  if (s.alarm != before.alarm) board::saveNumber("alarm", s.alarm);
  if (s.activity != before.activity) board::saveNumber("activity", s.activity);
  if (s.signs != before.signs) board::saveNumber("signs", s.signs);
  if (s.half != before.half) board::saveNumber("half", s.half);
  if (s.birthday != before.birthday) board::saveNumber("birthday", s.birthday);
}

int clockMinutes() {
  int64_t t = board::localTime();
  return t < 0 ? -1 : t % 86400 / 60;
}

namespace {

void drawSettings(const Settings& s) {
  g().fillScreen(PAPER);
  g().setFont(&fonts::DejaVu18);
  g().setTextDatum(textdatum_t::top_left);
  g().setTextColor(INK);
  g().drawString("Settings", 14, 12);
  std::string name = pet::petName();   // opens the page with all of them
  button(116, 6, 112, 32, "");
  if (g().textWidth(name.c_str()) > 104) g().setFont(&fonts::DejaVu9);
  g().drawString(name.c_str(), 172, 22);
  g().setTextDatum(textdatum_t::top_left);
  for (int row = 0; row < ROWS; row++) {
    int y = TOP + row * ROW;
    g().setFont(&fonts::DejaVu12);
    g().setTextDatum(textdatum_t::middle_left);
    g().setTextColor(INK);
    g().drawString(NAMES[row], 14, y + TALL / 2);
    if (row <= MINUTE) {
      button(116, y, 34, TALL, "-");
      button(194, y, 34, TALL, "+");
    }
    drawValue(row, s);
  }
  g().setTextDatum(textdatum_t::top_left);
  g().setTextColor(SOFT);
  g().setFont(&fonts::DejaVu9);
  char quiet[40];
  snprintf(quiet, sizeof(quiet), "Quiet from %02d:%02d to %02d:%02d", s.quietFrom / 60 % 24, s.quietFrom % 60, s.quietTo / 60 % 24, s.quietTo % 60);
  g().drawString(s.quietFrom == s.quietTo ? "No quiet hours" : quiet, 14, TOP + ROWS * ROW);
  button(12, 282, 216, 32, "Done");
}

}  // namespace

void showSettings(Settings& s, Finger& finger, BootButton& boot) {
  const Settings before = s;
  drawSettings(s);
  int heldRow = -1, heldBy = 0;
  uint32_t used = board::now(), repeatAt = 0;
  for (;;) {
    board::wait(10);
    finger.poll();
    boot.poll();
    uint32_t now = board::now();
    board::backlight(25 + 230 * s.brightness / 100);   // both lights show the effect of the settings
    pet::world.now = now;
    Colour c = pet::silenced ? Colour{0, 0, 0} : ledColour(pet::world, pet::mood, s);
    board::led(c.r, c.g, c.b);
    if (finger.down) used = now;
    if (boot.pressed || now - used >= CLOSES_AFTER || board::link().passkey) break;
    if (finger.pressed) {
      heldRow = -1;
      if (finger.at.y >= 274) break;
      if (finger.at.y < TOP - 4 && finger.at.x >= 110) {
        if (pet::showPets()) break;
        drawSettings(s);
        continue;
      }
      int row = finger.at.y < TOP - 2 ? -1 : (finger.at.y - TOP + 2) / ROW;
      if (row >= 0 && row < ROWS && finger.at.x >= 110) {
        heldBy = finger.at.x < 172 ? -1 : 1;
        change(row, heldBy, s);
        if (row <= MINUTE && row != VOLUME) heldRow = row;   // holding the button keeps counting
        repeatAt = now + 500;
      }
    } else if (finger.down && heldRow >= 0 && (int32_t)(now - repeatAt) >= 0) {
      change(heldRow, heldBy, s);
      repeatAt = now + 120;
    }
  }
  saveSettings(s, before);
}
