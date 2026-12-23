#include "web.h"

#include <ArduinoJson.h>
#include <math.h>

#include "../board.h"
#include "doodles.h"
#include "helper.h"
#include "hiding.h"
#include "hop.h"
#include "pages.h"
#include "pets.h"
#include "scene.h"
#include "sounds.h"
#include "weather.h"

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

void handlePage(JsonDocument& doc, bool fromComputer) {
  if (!doc["pull"].isNull()) {       // many times a second, so without an answer
    if (doc["pull"].is<JsonArray>() && fromComputer) pullCursor(doc["pull"][0] | NAN, doc["pull"][1] | NAN);
    else releaseCursor();
    return;
  }
  if (doc["look"].is<JsonArray>()) {   // the cursor crosses the page; also without an answer
    if (!finger.down && card != HANDS_CARD) lookToward(within(doc["look"][0] | 0, -1, 1), within(doc["look"][1] | 0, -1, 1), 2500);
    return;
  }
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
    settings.activity = within(wanted["activity"] | settings.activity, 0, 10);
    settings.signs = wanted["signs"] | settings.signs;
    if (wanted["south"].is<bool>()) settings.half = wanted["south"].as<bool>();
    int birthday = wanted["birthday"] | settings.birthday;
    if (validBirthday(birthday)) settings.birthday = birthday;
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
  if (doc["animal"].is<std::string>()) {
    int kind = 0;
    while (kind < ANIMALS && doc["animal"] != animalName((Animal)kind)) kind++;
    if (kind == ANIMALS) return refuse("The pet can't turn into that.");
    become((Animal)kind);
  }
  if (JsonObject wanted = doc["adopt"]) {   // a new pet, picked and named on the page
    int kind = 0;
    while (kind < ANIMALS && wanted["animal"] != animalName((Animal)kind)) kind++;
    const std::string name = cleanName(wanted["name"] | "");
    if (kind == ANIMALS || name.empty()) return refuse("A new pet needs an animal and a name.");
    if (!adopt((Animal)kind, name)) return refuse("Three pets is a full house. Remove one first.");
    introWanted = Intro::Hello;
  }
  if (doc["call"].is<int>()) callPet(doc["call"]);
  if (doc["sendOff"].is<int>()) sendOff(doc["sendOff"]);
  if (doc["fresh"] == "everything") startFresh();   // after which this one is a stranger too
  if (doc["hello"] | 0) tellDoodle();
  if (doc["doodle"].is<std::string>()) {
    if (const char* wrong = receiveDoodle(doc["doodle"])) return refuse(wrong);
  }
  if (JsonObject w = doc["weather"]) {
    if (const char* wrong = setWeather(w)) return refuse(wrong);
  }
  if (doc["hosting"] | false) pageHosts();
  if ((doc["found"] | false) && hidesOnPage()) findPet(board::now());
  if (doc["hop"].is<bool>()) {
    if (doc["hop"]) hopOver(board::now());
    else hopHome("the window closed");
  }
  if (doc["hopping"] | false) hopOn(board::now());
  if (doc["pat"] | false) patOnComputer(board::now());
  if (doc["tag"].is<bool>()) {      // cursor tag begins on the page, or is given up
    if (doc["tag"]) joinTag(board::now());
    else leaveTag("given up");
  }
  if (doc["tagging"] | false) stayInTag(board::now());
  if (doc["tagged"].is<int>()) {    // and is over, after this many seconds
    int lasted = within(doc["tagged"], 0, 3600);
    board::log("cursor tag, %d seconds", lasted);
    leaveTag("caught");
    if (lasted > board::loadNumber("tag", 0)) board::saveNumber("tag", lasted);
    if (cheerful()) mood.praise(board::now());
    kind(1);
  }
  if (doc["wear"].is<int>()) {
    Outfit o = (Outfit)within(doc["wear"], 0, (int)Outfit::Season);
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
  pet["animal"] = animalName(animal);
  pet["animals"] = ANIMALS;   // to choose from
  pet["most"] = MOST_PETS;
  JsonArray all = pet["pets"].to<JsonArray>();   // none until the first one has moved in
  for (int i = 0; i < MOST_PETS; i++) {
    const Resident r = residentAt(i);
    if (!r.here) continue;
    JsonObject one = all.add<JsonObject>();
    one["id"] = i;
    one["name"] = r.name;
    one["animal"] = animalName(r.animal);
    one["days"] = r.days;
    one["out"] = r.out;
  }
  pet["looks"] = true;        // at the cursor on the page
  pet["mood"] = moodName(mood.mood());
  pet["computer"] = board::link().computer;
  pet["due"] = card;
  pet["pace"] = pace();
  JsonObject set = pet["set"].to<JsonObject>();
  set["brightness"] = settings.brightness;
  set["volume"] = settings.volume;
  set["led"] = settings.led;
  set["saver"] = settings.saver;
  set["quietFrom"] = settings.quietFrom;
  set["quietTo"] = settings.quietTo;
  set["alarm"] = settings.alarm;
  set["activity"] = settings.activity;
  set["signs"] = settings.signs;
  if (settings.half < 0) set["south"] = nullptr;   // the page can tell
  else set["south"] = settings.half == 1;
  set["birthday"] = settings.birthday;
  pet["focus"] = (focus.left(board::now()) + 999) / 1000;   // seconds to go
  pet["treats"] = treats;
  pet["letters"] = letters();
  tellWeather(pet);
  pet["hiding"] = hidesOnPage() ? 2 : hiding() ? 1 : 0;
  pet["hop"] = hopState();
  pet["tagging"] = inField();
  pet["tag"] = board::loadNumber("tag", 0);   // the longest anyone has kept away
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

bool handleJson(const std::string& text, bool fromComputer) {
  if (text.empty() || text[0] != '{') return false;
  JsonDocument doc;
  if (deserializeJson(doc, text)) refuse("That didn't arrive in one piece. Try again.");
  else handlePage(doc, fromComputer);
  return true;
}

}  // namespace pet
