#include "web.h"

#include <ArduinoJson.h>

#include "../board.h"
#include "helper.h"
#include "pages.h"
#include "sounds.h"

namespace pet {
namespace {

int within(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

void refuse(const char* why) { board::send(std::string("{\"error\":\"") + why + "\"}"); }

void setTime(int64_t t) {
  if (t < REAL_DATE) return;
  int64_t gap = t - board::localTime();
  board::setLocalTime(t);
  if (gap > 60 || gap < -60) board::log("clock set by the web page");
}

void handlePage(JsonDocument& doc) {
  if (doc["time"].is<int64_t>()) setTime(doc["time"]);
  if (JsonObject wanted = doc["set"]) {
    const Settings before = settings;
    settings.brightness = within(wanted["brightness"] | settings.brightness, 10, 100);
    settings.volume = within(wanted["volume"] | settings.volume, 0, 100);
    if (settings.volume != before.volume) tryOut(Sound::Chirp);
    settings.led = wanted["led"] | settings.led;
    settings.saver = wanted["saver"] | settings.saver;
    settings.quietFrom = within(wanted["quietFrom"] | settings.quietFrom, 0, 1439);
    settings.quietTo = within(wanted["quietTo"] | settings.quietTo, 0, 1439);
    settings.alarm = within(wanted["alarm"] | settings.alarm, -1, 1439);
    settings.forward = within(wanted["forward"] | settings.forward, 0, 2);
    settings.signs = wanted["signs"] | settings.signs;
    saveSettings(settings, before);
  }
  if (doc["focus"].is<int>()) {   // minutes, or 0 to end it
    int minutes = doc["focus"];
    if (minutes > 0) startFocus(within(minutes, 5, 90));
    else endFocus();
  }
  if (doc["name"].is<std::string>()) {
    std::string wanted = cleanName(doc["name"]);
    if (wanted.empty()) return refuse("A name needs plain letters or numbers.");
    setName(wanted);
  }
  if (doc["wear"].is<int>()) {
    Outfit o = (Outfit)within(doc["wear"], 0, 3);
    if (!owns(o)) return refuse("That isn't unlocked yet.");
    wear(o);
  }
  if (JsonObject r = doc["add"]) {
    int repeat = r["repeat"] | 0;
    std::string text = r["text"] | "";
    int64_t at = r["at"] | (int64_t)0;
    if (text.empty() || at < REAL_DATE || repeat < 0 || repeat > 2) return refuse("That reminder needs some text and a time.");
    if (!reminders.add({0, at, (Repeat)repeat, r["important"] | false, text})) return refuse("There is only room for 20 reminders. Remove one first.");
    remindersChanged();
  }
  if (int id = doc["remove"] | 0) {
    reminders.remove(id);
    remindersChanged();
  }
  if (JsonObject t = doc["task"]) {   // add, or tick
    int id = t["id"] | 0;
    std::string text = t["text"] | "";
    if (id) markTask(id, t["done"] | false);
    else if (text.empty()) return refuse("That task needs some text.");
    else if (!tasks.add(text)) return refuse("The wall only holds 5 tasks. Remove one first.");
    board::saveText("tasks", tasks.save());
  }
  if (int id = doc["removeTask"] | 0) {
    tasks.remove(id);
    board::saveText("tasks", tasks.save());
  }
  tellPages = true;
}

}  // namespace

void tellState() {
  JsonDocument doc;
  JsonObject pet = doc["pet"].to<JsonObject>();
  pet["v"] = 1;
  pet["name"] = chosenName;   // empty until someone picks one
  pet["mood"] = moodName(mood.mood());
  pet["computer"] = board::link().computer;
  pet["due"] = card;
  JsonObject set = pet["set"].to<JsonObject>();
  set["brightness"] = settings.brightness;
  set["volume"] = settings.volume;
  set["led"] = settings.led;
  set["saver"] = settings.saver;
  set["quietFrom"] = settings.quietFrom;
  set["quietTo"] = settings.quietTo;
  set["alarm"] = settings.alarm;
  set["forward"] = settings.forward;
  set["signs"] = settings.signs;
  pet["focus"] = (focus.left(board::now()) + 999) / 1000;   // seconds to go
  pet["treats"] = treats;
  JsonObject grown = pet["growth"].to<JsonObject>();
  grown["days"] = growth.days();
  grown["next"] = growth.daysToNext();
  grown["nature"] = natureName(growth.nature());
  grown["wearing"] = (int)outfit;
  JsonArray gifts = grown["gifts"].to<JsonArray>();
  for (int i = 0; i < growth.shown(); i++) gifts.add(giftName((Gift)i));   // the rest stay a surprise
  JsonArray wall = pet["tasks"].to<JsonArray>();
  for (const Task& t : tasks.all()) {
    JsonObject item = wall.add<JsonObject>();
    item["id"] = t.id;
    item["done"] = t.done;
    item["text"] = t.text;
  }
  JsonArray list = pet["reminders"].to<JsonArray>();
  for (const Reminder& r : reminders.all()) {
    JsonObject item = list.add<JsonObject>();
    item["id"] = r.id;
    item["at"] = r.at;
    item["repeat"] = (int)r.repeat;
    item["important"] = r.important;
    item["text"] = r.text;
  }
  std::string text;
  serializeJson(doc, text);
  board::send(text);
}

bool handleJson(const std::string& text) {
  if (text.empty() || text[0] != '{') return false;
  JsonDocument doc;
  if (deserializeJson(doc, text)) refuse("That didn't arrive in one piece. Try again.");
  else handlePage(doc);
  return true;
}

}  // namespace pet
