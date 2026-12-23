#include "tasks.h"

#include <ArduinoJson.h>

#include "plain.h"

int Tasks::add(const std::string& text) {
  if (list_.size() >= MOST) return 0;
  list_.push_back({++lastId_, false, plainText(text, LONGEST)});
  return lastId_;
}

bool Tasks::remove(int id) {
  for (size_t i = 0; i < list_.size(); i++) {
    if (list_[i].id != id) continue;
    list_.erase(list_.begin() + i);
    return true;
  }
  return false;
}

bool Tasks::setDone(int id, bool done) {
  for (Task& t : list_) {
    if (t.id != id || t.done == done) continue;
    t.done = done;
    return true;
  }
  return false;
}

void Tasks::clearDone() {
  for (size_t i = list_.size(); i-- > 0;)
    if (list_[i].done) list_.erase(list_.begin() + i);
}

int Tasks::open() const {
  int n = 0;
  for (const Task& t : list_) n += !t.done;
  return n;
}

std::string Tasks::save() const {
  JsonDocument doc;
  JsonArray a = doc.to<JsonArray>();
  for (const Task& t : list_) {
    JsonArray item = a.add<JsonArray>();
    item.add(t.done ? 1 : 0);
    item.add(t.text);
  }
  std::string text;
  serializeJson(doc, text);
  return text;
}

void Tasks::load(const std::string& text) {
  JsonDocument doc;
  list_.clear();
  if (deserializeJson(doc, text)) return;
  for (JsonArray item : doc.as<JsonArray>()) {
    int id = add(item[1] | "");
    if (id) setDone(id, (item[0] | 0) != 0);
  }
}
