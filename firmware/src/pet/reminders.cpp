#include "reminders.h"

#include <ArduinoJson.h>

#include <algorithm>

#include "plain.h"

namespace {

constexpr int64_t DAY = 86400, SNOOZE = 600;

int weekday(int64_t t) { return (t / DAY + 4) % 7; }   // 0 is Sunday; 1970 began on a Thursday

int64_t nextTime(const Reminder& r, int64_t now) {
  int64_t t = r.at;
  do t += DAY; while (t <= now || (r.repeat == Repeat::Weekdays && (weekday(t) == 0 || weekday(t) == 6)));
  return t;
}

}  // namespace

int64_t firstTime(int minutes, Repeat repeat, int64_t now) {
  int64_t t = now / DAY * DAY + minutes * 60;
  while (t <= now || (repeat == Repeat::Weekdays && (weekday(t) == 0 || weekday(t) == 6))) t += DAY;
  return t;
}

void Reminders::sort() {
  std::stable_sort(list_.begin(), list_.end(), [](const Reminder& a, const Reminder& b) { return a.at < b.at; });
}

int Reminders::add(Reminder r) {
  if (list_.size() >= MOST) return 0;
  r.id = ++lastId_;
  r.text = plainText(r.text, LONGEST);
  list_.push_back(r);
  sort();
  return r.id;
}

bool Reminders::remove(int id) {
  auto it = std::find_if(list_.begin(), list_.end(), [&](const Reminder& r) { return r.id == id; });
  if (it == list_.end()) return false;
  list_.erase(it);
  return true;
}

const Reminder* Reminders::due(int64_t now, bool quiet) const {
  for (const Reminder& r : list_) {
    if (r.at > now) break;
    if (quiet && !r.important) continue;
    if (r.id == snoozed_ && now < snoozedUntil_) continue;
    return &r;
  }
  return nullptr;
}

void Reminders::track(int64_t now, bool quiet) {
  const Reminder* r = due(now, quiet);
  int id = r ? r->id : 0;
  if (id != asking_) askingSince_ = now;
  asking_ = id;
}

int64_t Reminders::dueSince(int64_t now) const { return asking_ ? now - askingSince_ : 0; }

void Reminders::done(int64_t now) {
  for (size_t i = 0; i < list_.size(); i++) {
    if (list_[i].id != asking_) continue;
    if (list_[i].repeat == Repeat::Once) list_.erase(list_.begin() + i);
    else list_[i].at = nextTime(list_[i], now);
    break;
  }
  asking_ = 0;
  sort();
}

void Reminders::snooze(int64_t now) {
  snoozed_ = asking_;
  snoozedUntil_ = now + SNOOZE;
  asking_ = 0;
}

std::string Reminders::save() const {
  JsonDocument doc;
  JsonArray a = doc.to<JsonArray>();
  for (const Reminder& r : list_) {
    JsonArray item = a.add<JsonArray>();
    item.add(r.at);
    item.add((int)r.repeat);
    item.add(r.important ? 1 : 0);
    item.add(r.text);
  }
  std::string text;
  serializeJson(doc, text);
  return text;
}

void Reminders::load(const std::string& text) {
  JsonDocument doc;
  list_.clear();
  if (deserializeJson(doc, text)) return;
  for (JsonArray item : doc.as<JsonArray>()) {
    int repeat = item[1] | 0;
    add({0, item[0] | (int64_t)0, repeat >= 0 && repeat <= 2 ? (Repeat)repeat : Repeat::Once, (item[2] | 0) != 0, item[3] | ""});
  }
}
