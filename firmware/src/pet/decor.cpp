#include "decor.h"

#include <math.h>
#include <stdio.h>

#include "../board.h"
#include "../deskpet_art.h"
#include "sounds.h"
#include "ui.h"
#include "weather.h"

namespace pet {
namespace {

constexpr uint32_t CONFETTI = 6000;
constexpr int PAPER_STAYS = 5 * 60;   // minutes

uint32_t confettiSince = 0;
int candleOutOn = 0;                  // the day somebody blew it out
bool paper = false;
int paperRead = -1;                   // the day it was last read

Season season() { return seasonOf(today.month, settings.half == 1); }

struct Window {
  Area pane;
  const Picture *spring, *autumn, *winter, *winterNight;   // the room itself shows a summer's day and other nights
};

const Window* windowIn(Room r) {
  static const Window LIVING = {{6, 6, 30, 20}, &living_spring, &living_autumn, &living_winter, &living_winternight};
  static const Window DESK = {{7, 6, 46, 21}, &desk_spring, &desk_autumn, &desk_winter, &desk_winternight};
  static const Window BEDROOM = {{7, 7, 46, 19}, &bed_spring, &bed_autumn, &bed_winter, &bed_winternight};
  return r == Room::Living ? &LIVING : r == Room::Desk ? &DESK : r == Room::Bedroom ? &BEDROOM : nullptr;
}

// Petals, leaves or snowflakes, drifting down behind the window's middle bar.
void drift(const Area& pane, int count, int width, uint32_t fall, uint16_t one, uint16_t other) {
  const uint32_t now = world.now;
  const int deep = pane.h + 4;
  for (int i = 0; i < count; i++) {
    uint32_t steps = now / fall + i * 11;
    int lap = steps / deep, y = steps % deep - 2;
    int x = (i * pane.w / count + lap * 7 + lroundf(2 * sinf(now / 900.0f + i * 1.7f)) + pane.w) % pane.w;
    uint8_t c = canvas.colour(i % 2 ? other : one);
    for (int k = 0; k < width; k++) {
      int at = x + k, bar = pane.w / 2 - 1;
      if (y >= 0 && y < pane.h && at < pane.w && at != bar && at != bar + 1) canvas.cell(pane.x + at, pane.y + y, c);
    }
  }
}

void fireflies(const Area& pane) {
  const uint32_t now = world.now;
  for (int i = 0; i < 3; i++) {
    if ((now + i * 1300) % 3900 >= 1500) continue;   // each glows for a while
    int x = (i * 2 + 1) * pane.w / 6 + lroundf(3 * sinf(now / 2100.0f + i * 2)), y = pane.h - 4 - i + lroundf(1.4f * cosf(now / 1700.0f + i));
    canvas.cell(pane.x + x, pane.y + y, canvas.colour(0xFFEB));
  }
}

uint8_t shade(uint32_t rgb) { return canvas.colour((rgb >> 19 & 0x1F) << 11 | (rgb >> 10 & 0x3F) << 5 | (rgb >> 3 & 0x1F)); }

bool isBar(const Area& pane, int x) { return x == pane.w / 2 - 1 || x == pane.w / 2; }

// Turns the painted sky into the real one. Hills, trees and the window's bar stay as they are.
void drawWeather(const Area& pane, Sky sky, bool night) {
  struct Look { uint32_t sky, cloud, dark; };
  static const Look DAY[] = {{0xB9C6D2, 0xE4EAEF, 0xD0DAE2}, {0xD3D9DB, 0xE6E9EA, 0xDDE2E3}, {0x8FA6BD, 0xC3CEDB, 0xAAB9CA}, {0xC5CFDA, 0xECF0F4, 0xDAE1E8}, {0x66758C, 0x98A5B5, 0x7F8DA1}};
  static const Look NIGHT[] = {{0x232B4D, 0x414B6E, 0x323B5E}, {0x3A4260, 0x4E5673, 0x444C69}, {0x1C2340, 0x39425F, 0x2B3350}, {0x2E3757, 0x525C7E, 0x414A6B}, {0x151A30, 0x333B55, 0x252C44}};
  const Look& look = (night ? NIGHT : DAY)[(int)sky - (int)Sky::Cloudy];
  static const uint32_t SKIES[] = {0xA9DCF5, 0xB5E3F5, 0xDFE3D8, 0xA9BDD3, 0x1F2757}, LIGHTS[] = {0xFFD45E, 0xFFE28A, 0xFFD98A, 0xF4ECD2, 0xFFF1C4, 0xDFE6FF};
  static const uint32_t PAINTED[] = {0xF4F1EA, 0xD5DDE6, 0xFFFFFF};
  const uint8_t open = shade(look.sky), cloud = shade(look.cloud), dark = shade(look.dark);
  uint8_t hidden[16];
  int count = 0;
  for (uint32_t c : SKIES) hidden[count++] = shade(c);
  for (uint32_t c : LIGHTS) hidden[count++] = shade(c);
  for (uint32_t c : PAINTED) hidden[count++] = shade(c);
  if (today.known() && season() == Season::Winter) count--;   // white is the snow on the ground
  for (int y = 0; y < pane.h; y++)
    for (int x = 0; x < pane.w; x++) {
      const uint8_t c = canvas.at(pane.x + x, pane.y + y);
      for (int i = 0; i < count; i++)
        if (c == hidden[i]) canvas.cell(pane.x + x, pane.y + y, open);
    }

  const uint32_t now = world.now;
  auto over = [&](int x, int y, uint8_t c) {   // behind the trees and the bar
    if (x < 0 || x >= pane.w || y < 0 || y >= pane.h) return;
    const uint8_t was = canvas.at(pane.x + x, pane.y + y);
    if (was == open || was == cloud || was == dark) canvas.cell(pane.x + x, pane.y + y, c);
  };
  if (sky != Sky::Fog) {
    static const struct { int from, to; } ROWS[] = {{4, 9}, {2, 12}, {0, 15}, {1, 14}};
    const int wide = pane.w + 18, clouds = pane.w / 9;
    for (int i = 0; i < clouds; i++) {
      int left = (i * wide / clouds + now / (i % 2 ? 2300 : 3100)) % wide - 16, top = i % 2 ? 3 : 0;
      for (int j = 0; j < 4; j++)
        for (int x = ROWS[j].from; x < ROWS[j].to; x++) over(left + x, top + j, i % 2 ? cloud : dark);
    }
  }
  if (sky == Sky::Snow) drift(pane, pane.w / 4, 1, 260, 0xFFFF, 0xE73C);
  if (sky == Sky::Rain || sky == Sky::Storm) {
    const uint8_t drop = shade(night ? 0x7F92C4 : 0xDCECFF);
    const int drops = pane.w * (sky == Sky::Storm ? 3 : 2) / 4, deep = pane.h + 6;
    for (int i = 0; i < drops; i++) {
      const uint32_t fallen = now / 45 + i * 13;
      const int x = (i * 7 + i / 3 + fallen / deep * 5) % pane.w, y = fallen % deep - 3;
      for (int k = 0; k < 2; k++)
        if (x - k >= 0 && y + k >= 0 && y + k < pane.h && !isBar(pane, x - k)) canvas.cell(pane.x + x - k, pane.y + y + k, drop);
    }
  }
  if (sky == Sky::Storm && now % 9000 < 220) {   // a flash now and then, only behind the clouds
    int x = pane.w * (now / 9000 % 2 ? 3 : 1) / 4;
    for (int y = 4; y < pane.h - 7; y++) {
      over(x, y, shade(0xFFE28A));
      over(x + 1, y, shade(0xFFE28A));
      x += y % 4 < 2 ? -1 : y % 4 == 2 ? 2 : 0;
    }
  }
  if (sky == Sky::Fog)
    for (int y = pane.h / 4; y < pane.h; y++)
      for (int x = 0; x < pane.w; x++) {
        int along = (x + now / (y % 2 ? 900 : 1300) + y * 7) % 26;   // bands of mist
        if (along < 19 && !isBar(pane, x)) canvas.cell(pane.x + x, pane.y + y, y % 3 ? cloud : dark);
      }
}

int candles() { return candleOutOn == today.number ? 0 : 1; }

}  // namespace

void drawOutside(Room shown, bool night) {
  const Window* w = windowIn(shown);
  if (!w) return;
  const Season s = season();
  const Sky sky = skyNow();
  if (today.known()) {
    const Picture* view = night ? (s == Season::Winter ? w->winterNight : nullptr)
                        : s == Season::Spring ? w->spring : s == Season::Autumn ? w->autumn : s == Season::Winter ? w->winter : nullptr;
    if (view) canvas.draw(*view, w->pane.x, w->pane.y);
  }
  if (sky > Sky::Clear) drawWeather(w->pane, sky, night);
  if (!today.known() || sky > Sky::Cloudy) return;
  if (night && s == Season::Summer && sky != Sky::Cloudy) fireflies(w->pane);
  if (world.now / MINUTE % 8 >= 3) return;   // now and then something drifts by
  if (s == Season::Winter && sky == Sky::Unknown) drift(w->pane, w->pane.w / 5, 1, 260, 0xFFFF, 0xE73C);
  if (night) return;
  if (s == Season::Spring) drift(w->pane, w->pane.w / 10, 1, 420, 0xF5D9, 0xFF3D);
  if (s == Season::Autumn) drift(w->pane, w->pane.w / 10, 2, 340, 0xDB85, 0xBA25);
}

bool overWindow(Room shown, board::Point p) {
  const Window* w = windowIn(shown);
  return w && w->pane.has(p);
}

Outfit dressed() {
  if (party()) return Outfit::PartyHat;
  if (outfit != Outfit::Season) return outfit;
  if (!today.known()) return Outfit::None;
  static const Outfit HATS[] = {Outfit::Wreath, Outfit::SunHat, Outfit::Acorn, Outfit::Bobble};
  return HATS[(int)season()];
}

// ---------------------------------------------------------------- a birthday

bool party() { return isBirthday(today, settings.birthday); }

void followParty(uint32_t now) {
  if (!party() || !lastFinger || finger.down || card || mood.phase() != Phase::Day) return;
  uint32_t since = now - lastFinger;
  if (since < 500 || since > 5000 || since > now || !cheerful()) return;
  static int greeted = board::loadNumber("greeted", 0);
  if (greeted == today.number) return;
  greeted = today.number;
  board::saveNumber("greeted", greeted);
  board::log("happy birthday");
  confettiSince = now | 1;
  say(Sound::Birthday);
  mood.welcome(now);
}

void tapCake(uint32_t now) {
  if (candles() == 0) {
    candleOutOn = 0;
    board::log("candle lit");
    return;
  }
  static int wished = 0;
  candleOutOn = today.number;
  confettiSince = now | 1;
  board::log("candle blown out");
  say(Sound::Whoosh);
  mood.praise(now);
  if (wished != today.number) kind(2);
  wished = today.number;
}

void drawBunting() { canvas.draw(prop_bunting, 0, 0); }

void drawCake() {
  canvas.draw(candles() ? prop_cake : prop_cakeout, 41, 58);
  if (candles() && world.now / 300 % 2) canvas.cell(49, 57, canvas.colour(0xF527));   // the flame flickers
  if (!candles() && isWithin(1500, confettiSince, world.now)) canvas.draw(symbol_steam, 49, 58 - (int)(world.now - confettiSince) / 300);
}

void celebrate(uint32_t now) { confettiSince = now | 1; }

void drawConfetti() {
  if (!isWithin(CONFETTI, confettiSince, world.now)) return;
  static const uint16_t COLOURS[] = {0xE28D, 0xF5C9, 0x5C7A, 0x658B, 0xFE1A};
  const int at = world.now - confettiSince;
  for (int i = 0; i < 45; i++) {
    int y = (at - i * 37 % 2200) / (30 + i % 5 * 6);
    if (at < i * 37 % 2200) continue;
    int x = (i * 23 + 7) % Canvas::W + lroundf(2 * sinf(at / 260.0f + i));
    canvas.cell(x, y, canvas.colour(COLOURS[i % 5]));
    if (at / 180 % 3 != i % 3) canvas.cell(x + 1, y, canvas.colour(COLOURS[i % 5]));   // flutters
  }
}

// ---------------------------------------------------------------- the morning paper

bool paperHere() { return paper; }

void followPaper() {
  if (paperRead < 0) paperRead = board::loadNumber("paper", 0);
  bool here = false;
  if (today.known() && paperRead != today.number && !isAsleep()) {
    int start = settings.quietFrom == settings.quietTo ? 5 * 60 : settings.quietTo;
    here = (world.clock - start + 1440) % 1440 < PAPER_STAYS;
  }
  if (here && !paper) board::log("the paper is here");
  paper = here;
}

void drawPaper() { canvas.draw(prop_newspaper, 1, 67); }

void showPaper() {
  static const char* const DAYS[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  static const char* const MONTHS[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
  paperRead = today.number;
  board::saveNumber("paper", paperRead);
  title(party() ? "Happy birthday!" : world.clock < 12 * 60 ? "Good morning" : "Hello");
  char text[48];
  snprintf(text, sizeof(text), "%s %d %s", DAYS[today.weekday], today.day, MONTHS[today.month - 1]);
  auto small = [](const char* text, int y, uint32_t colour) { words(text, 14, y, colour); };
  small(text, 40, SOFT);
  g().fillRect(14, 62, 212, 2, INK);

  const int64_t now = board::localTime(), midnight = (now / 86400 + 1) * 86400;
  const Reminder* first = nullptr;
  int more = 0;
  for (const Reminder& r : reminders.all()) {
    if (r.at < now || r.at >= midnight) continue;
    if (first) more++;
    else first = &r;
  }
  int y = 74;
  const std::string weather = weatherToday();
  if (!weather.empty()) {
    small(weather.c_str(), y - 2, INK);
    y += 20;
  }
  const int gap = weather.empty() ? 17 : 16, most = weather.empty() ? 4 : 3;   // it all has to fit
  if (first) {
    int at = first->at % 86400 / 60;
    if (more) snprintf(text, sizeof(text), "First, at %02d:%02d (%d more later)", at / 60, at % 60, more);
    else snprintf(text, sizeof(text), "At %02d:%02d", at / 60, at % 60);
    small(text, y, SOFT);
    std::string lines[4];
    int count = wrap(first->text, 212, lines, most);
    if (count > most) {
      count = most;
      wrap(lines[most - 1] + "...", 212, &lines[most - 1], 1);
    }
    for (int i = 0; i < count; i++) small(lines[i].c_str(), y + 18 + i * 16, INK);
    y += 30 + count * 16;
  }
  int open = 0;
  for (const Task& t : tasks.all()) {
    if (t.done) continue;
    if (!open++) small("To do", y, SOFT);
    g().fillRoundRect(16, y + 6 + open * gap, 5, 5, 1, BUTTON);
    std::string lines[1];
    g().setFont(&fonts::DejaVu12);
    bool cut = wrap(t.text, 186, lines, 1) > 1;
    g().setTextDatum(textdatum_t::top_left);
    g().setTextColor(INK);
    g().drawString((lines[0] + (cut ? "..." : "")).c_str(), 28, y + 2 + open * gap);
  }
  if (!first && !open) {
    small("Nothing planned today.", y, INK);
    small(party() ? "Enjoy your day!" : "Enjoy the quiet.", y + 18, SOFT);
  }
  button(12, 280, 216, 34, "Close");
  PageWait page(MINUTE);
  board::Point p;
  while (page.touch(p))
    if (p.y >= 274) return;
}

}  // namespace pet
