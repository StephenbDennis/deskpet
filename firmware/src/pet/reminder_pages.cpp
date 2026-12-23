// Setting a reminder on the pet: what it is, then when. There is no keyboard, so the
// words come from a short list; the web page takes any words.
#include <stdio.h>

#include "ui.h"

namespace pet {
namespace {

constexpr int DAY = 86400;
constexpr int TOP = 46, ROW = 44, ROWS = 5;

// These return false when the page closed by itself, which closes all of them.

std::string dayName(int64_t at, int64_t now) {
  static const char* const DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  int64_t days = at / DAY - now / DAY;
  if (days < 0) return "Earlier";
  if (days == 0) return "Today";
  if (days == 1) return "Tomorrow";
  if (days < 7) return DAYS[(at / DAY + 4) % 7];
  return "In " + std::to_string((int)days) + " days";
}

std::string whenOf(const Reminder& r, int64_t now) {
  char time[8];
  int minutes = r.at % DAY / 60;
  snprintf(time, sizeof(time), "%02d:%02d", minutes / 60 % 24, minutes % 60);
  std::string day = r.repeat == Repeat::Daily ? "Every day" : r.repeat == Repeat::Weekdays ? "Every weekday" : dayName(r.at, now);
  return day + " " + time;
}

void small(const char* text, int x, int y, uint32_t colour = INK) {
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::top_left);
  g().setTextColor(colour);
  g().drawString(text, x, y);
}

bool showOne(const Reminder r) {   // a copy, since it may be removed
  title("Reminder");
  std::string lines[4];
  g().setFont(&fonts::DejaVu18);
  int count = wrap(r.text, 212, lines, 4);
  for (int i = 0; i < count && i < 4; i++) g().drawString(lines[i].c_str(), 14, 70 + i * 24);
  small(whenOf(r, board::localTime()).c_str(), 14, 180, SOFT);
  twoButtons("Remove", "Back");
  PageWait page;
  board::Point p;
  while (page.touch(p)) {
    if (p.y < BUTTONS - 6) continue;
    if (p.x < 120) {
      reminders.remove(r.id);
      remindersChanged();
      board::log("reminder removed on the pet");
    }
    return true;
  }
  return false;
}

bool chooseWhat(std::string& text) {   // leaves the text empty for Back
  static const char* const WORDS[] = {"Drink water", "Stretch", "Take a break", "Call back", "Check oven", "Medicine", "Time to go", "Something"};
  title("Remind me:");
  for (int i = 0; i < 8; i++) button(12 + i % 2 * 112, TOP + i / 2 * 56, 104, 48, WORDS[i]);
  button(12, 280, 216, 34, "Back");
  text.clear();
  PageWait page;
  board::Point p;
  while (page.touch(p)) {
    if (p.y >= 274) return true;
    if (p.y < TOP || p.y >= TOP + 4 * 56) continue;
    text = WORDS[(p.y - TOP) / 56 * 2 + (p.x >= 120)];
    return true;
  }
  return false;
}

bool chooseWhen(const std::string& text) {
  static const char* const REPEATS[] = {"Just once", "Every day", "Every weekday"};
  constexpr int ROW_HOUR = 134, ROW_MINUTE = 178, ROW_REPEAT = 222;
  int minutes = (board::localTime() % DAY / 60 + 14) / 5 * 5 % 1440;   // 10 to 15 minutes from now
  int repeat = 0;
  title(text.c_str());
  small("Hour", 14, ROW_HOUR + 12);
  small("Minute", 14, ROW_MINUTE + 12);
  for (int y : {ROW_HOUR, ROW_MINUTE}) {
    button(92, y, 64, 38, "-");
    button(164, y, 64, 38, "+");
  }
  twoButtons("Cancel", "Set");
  PageWait page;
  board::Point p;
  for (;;) {
    int64_t now = board::localTime(), at = firstTime(minutes, (Repeat)repeat, now);
    char time[8];
    snprintf(time, sizeof(time), "%02d:%02d", minutes / 60 % 24, minutes % 60);
    g().fillRect(0, 44, 240, 80, PAPER);
    g().setTextDatum(textdatum_t::middle_center);
    g().setTextColor(INK);
    g().setFont(&fonts::DejaVu40);
    g().drawString(time, 120, 70);
    g().setFont(&fonts::DejaVu12);
    g().setTextColor(SOFT);
    std::string day = dayName(at, now);
    if (repeat) day = "from " + (day == "Today" ? "today" : day == "Tomorrow" ? "tomorrow" : day);
    g().drawString(day.c_str(), 120, 108);
    button(12, ROW_REPEAT, 216, 38, REPEATS[repeat]);
    if (!page.touch(p)) return false;
    if (p.y >= BUTTONS - 6) {
      if (p.x < 120) return true;
      now = board::localTime();
      if (reminders.add({0, firstTime(minutes, (Repeat)repeat, now), (Repeat)repeat, false, text})) board::log("reminder set on the pet for %s", time);
      remindersChanged();
      return true;
    }
    int by = p.x >= 160 ? 1 : p.x >= 88 ? -1 : 0;
    if (p.y >= ROW_REPEAT) repeat = (repeat + 1) % 3;
    else if (p.y >= ROW_MINUTE) minutes = minutes / 60 * 60 + (minutes % 60 + by * 5 + 60) % 60;
    else if (p.y >= ROW_HOUR) minutes = (minutes + by * 60 + 1440) % 1440;
  }
}

// Which reminder was tapped, or one of these
constexpr int CLOSE = -1, NEW = -2, TIMED_OUT = -3;

int showList() {
  title("Reminders");
  const bool dated = board::localTime() >= REAL_DATE;
  const std::vector<Reminder>& all = reminders.all();
  const bool full = all.size() >= Reminders::MOST;
  int shown = !dated ? 0 : all.size() > ROWS ? ROWS - 1 : all.size();
  if (!dated) {
    const char* const LINES[] = {"I know the time, but not", "the date. Open the web page", "once and press Connect."};
    for (int i = 0; i < 3; i++) small(LINES[i], 14, 64 + i * 18);
  } else if (all.empty()) {
    small("Nothing planned.", 14, 64, SOFT);
  }
  for (int i = 0; i < shown; i++) {
    std::string lines[1];
    g().setFont(&fonts::DejaVu12);
    if (wrap(all[i].text, 200, lines, 1) > 1) lines[0] += "..";
    small(lines[0].c_str(), 14, TOP + i * ROW + 4);
    small(whenOf(all[i], board::localTime()).c_str(), 14, TOP + i * ROW + 21, SOFT);
  }
  if (dated && all.size() > ROWS) {
    std::string more = "and " + std::to_string(all.size() - shown) + " more on the web page";
    small(more.c_str(), 14, TOP + shown * ROW + 12, SOFT);
  }
  if (dated && !full) twoButtons("Close", "New");
  else button(12, 280, 216, 34, "Close");
  PageWait page;
  board::Point p;
  while (page.touch(p)) {
    if (p.y >= BUTTONS - 6) return dated && !full && p.x >= 120 ? NEW : CLOSE;
    int i = (p.y - TOP) / ROW;
    if (p.y >= TOP && i < shown) return i;
  }
  return TIMED_OUT;
}

}  // namespace

void showReminders() {
  for (;;) {
    int choice = showList();
    if (choice >= 0) {
      if (!showOne(reminders.all()[choice])) return;
    } else if (choice == NEW) {
      std::string text;
      if (!chooseWhat(text) || (!text.empty() && !chooseWhen(text))) return;
    } else {
      return;
    }
  }
}

}  // namespace pet
