#include "growth.h"

#include <stdio.h>

namespace {

constexpr int NEEDS[GIFTS] = {20, 50, 90, 140, 200, 270, 350, 440, 550};   // bond points
constexpr int TURNS = 30, LEAD = 10, FADES = 20;   // scores: to take on a nature, to replace another, to lose it

int within(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

}  // namespace

const char* giftName(Gift g) {
  static const char* const NAMES[GIFTS] = {"twirl", "star ball", "scarf", "somersault", "paper plane", "top hat", "juggling", "vanishing", "crown"};
  return NAMES[(int)g];
}

const char* natureName(Nature n) {
  static const char* const NAMES[] = {"easygoing", "cuddly", "cheeky", "shy"};
  return NAMES[(int)n];
}

bool Growth::kindness(int points) {
  points = within(points, 0, MOST_KINDNESS - kindToday_);
  kindToday_ += points;
  bond_ += points;
  return points > 0;
}

bool Growth::treated(Nature n, int points) {
  if (n == Nature::Easygoing) return false;
  int i = (int)n - 1;
  points = within(points, 0, MOST_TREATED - today_[i]);
  today_[i] += points;
  score_[i] = within(score_[i] + points, 0, 100);
  judge();
  return points > 0;
}

void Growth::newDay() {
  days_++;
  bond_ += A_DAY;
  kindToday_ = 0;
  for (int i = 0; i < 3; i++) {
    today_[i] = 0;
    score_[i] -= (score_[i] + 7) / 8;
  }
  judge();
}

void Growth::judge() {
  int best = 0;
  for (int i = 1; i < 3; i++)
    if (score_[i] > score_[best]) best = i;
  int mine = nature_ == Nature::Easygoing ? 0 : score_[(int)nature_ - 1];
  if (score_[best] >= TURNS && score_[best] >= mine + LEAD) nature_ = (Nature)(best + 1);
  else if (mine < FADES) nature_ = Nature::Easygoing;
}

int Growth::unlocked() const {
  int n = 0;
  while (n < GIFTS && bond_ >= NEEDS[n]) n++;
  return n;
}

int Growth::daysToNext() const {
  int n = unlocked();
  return n == GIFTS ? 0 : (NEEDS[n] - bond_ + A_DAY - 1) / A_DAY;
}

std::string Growth::save() const {
  char text[96];
  snprintf(text, sizeof(text), "1 %d %d %d %d %d %d %d %d", bond_, days_, shown_, kindToday_, score_[0], score_[1], score_[2], (int)nature_);
  return text;
}

void Growth::load(const std::string& text) {
  int bond, days, shown, kind, a, b, c, nature;
  if (sscanf(text.c_str(), "1 %d %d %d %d %d %d %d %d", &bond, &days, &shown, &kind, &a, &b, &c, &nature) != 8) return;
  bond_ = within(bond, 0, 1000000);
  days_ = within(days, 0, 100000);
  shown_ = within(shown, 0, unlocked());
  kindToday_ = within(kind, 0, MOST_KINDNESS);
  score_[0] = within(a, 0, 100);
  score_[1] = within(b, 0, 100);
  score_[2] = within(c, 0, 100);
  nature_ = (Nature)within(nature, 0, 3);
}
