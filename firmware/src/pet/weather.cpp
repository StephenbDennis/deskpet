#include "weather.h"

#include <math.h>
#include <stdio.h>

#include "../board.h"
#include "control.h"
#include "helper.h"
#include "ui.h"

namespace pet {
namespace {

using board::Lookup;

constexpr uint32_t FIRST = 20000;          // after starting, once Bluetooth has settled
constexpr uint32_t EVERY = 6 * HOUR, SOON = 5 * MINUTE, LATER = HOUR;

struct Station {
  std::string network, password, place;
  int lat = 0, lon = 0;                    // in tenths of a degree
  bool fahrenheit = false;
  bool ready() const { return !network.empty() && !place.empty(); }
} station;

Forecast forecast;
Lookup last = Lookup::None;                // how the last one went, or Busy
int64_t checked = 0;                       // local time of the last forecast
uint32_t next = FIRST;
int failures = 0;
bool outdated = false;                     // the place or network changed while it was looking

int shown(int tenths) { return lroundf(station.fahrenheit ? tenths * 0.18f + 32 : tenths / 10.0f); }
const char* unit() { return station.fahrenheit ? "^F" : "^C"; }

void learn(const std::string& body, int64_t utc) {
  const Sky before = skyNow();
  if (!forecast.read(body)) {
    last = Lookup::NoAnswer;
    return;
  }
  if (board::localTime() < REAL_DATE && utc > REAL_DATE) {   // no page has set the clock since the power came on
    board::setLocalTime(utc + forecast.offset);
    board::log("clock set by the weather");
  }
  checked = board::localTime();
  const Sky sky = skyNow();
  board::log("weather: %s", skyName(sky));
  if (sky == Sky::Clear && before != Sky::Clear && before != Sky::Unknown && mood.phase() == Phase::Day && !focusing() && cheerful()) mood.praise(world.now);   // the sun is out
}

}  // namespace

void loadWeather() {
  station.network = board::loadText("wifi");
  station.password = board::loadText("wifiKey");
  station.place = board::loadText("place");
  station.lat = board::loadNumber("lat", 0);
  station.lon = board::loadNumber("lon", 0);
  station.fahrenheit = board::loadNumber("fahrenheit", 0);
}

const char* setWeather(JsonObject w) {
  if (w["forget"] | false) {
    for (const char* key : {"wifi", "wifiKey", "place"}) board::saveText(key, "");
    for (const char* key : {"lat", "lon", "fahrenheit"}) board::saveNumber(key, 0);
    station = Station();
    forecast = Forecast();
    if (last == Lookup::Busy) outdated = true;
    else last = Lookup::None;
    checked = 0;
    board::log("weather: network and place forgotten");
    return nullptr;
  }
  if (w["fahrenheit"].is<bool>()) {
    station.fahrenheit = w["fahrenheit"];
    board::saveNumber("fahrenheit", station.fahrenheit);
  }
  bool changed = w["now"] | false;
  if (w["network"].is<std::string>()) {
    std::string network = w["network"], password = w["password"] | "";
    if (network.empty() || network.size() > 32) return "A Wi-Fi name has 1 to 32 letters.";
    if (!password.empty() && (password.size() < 8 || password.size() > 63)) return "A Wi-Fi password has 8 to 63 letters.";
    station.network = network;
    station.password = password;
    board::saveText("wifi", network);
    board::saveText("wifiKey", password);
    changed = true;
  }
  if (w["place"].is<std::string>()) {
    float lat = w["lat"] | 999.0f, lon = w["lon"] | 999.0f;
    std::string place = w["place"];
    if (place.empty() || place.size() > 60 || !(fabsf(lat) <= 90) || !(fabsf(lon) <= 180)) return "That place didn't arrive in one piece. Try again.";
    station.place = place;
    station.lat = lroundf(lat * 10);
    station.lon = lroundf(lon * 10);
    board::saveText("place", place);
    board::saveNumber("lat", station.lat);
    board::saveNumber("lon", station.lon);
    forecast = Forecast();
    checked = 0;
    changed = true;
  }
  if (changed) {
    failures = 0;
    next = board::now();
    outdated = last == Lookup::Busy;
  }
  return nullptr;
}

void tellWeather(JsonObject pet) {
  JsonObject w = pet["weather"].to<JsonObject>();
  w["network"] = station.network;
  w["place"] = station.place;
  w["fahrenheit"] = station.fahrenheit;
  w["state"] = (int)last;
  w["checked"] = checked;
  if (const Forecast::Hour* h = forecast.at(board::localTime())) {
    w["sky"] = skyName(h->sky);
    w["warm"] = shown(h->warm);
  }
}

void followWeather(uint32_t now) {
  if (last == Lookup::Busy) {
    std::string body;
    int64_t utc = -1;
    Lookup r = board::lookedUp(body, utc);
    if (r == Lookup::Busy) return;
    saveMemory(false);
    if (outdated) {
      outdated = false;
      last = Lookup::None;
      next = now;
      return;
    }
    last = r;
    if (r == Lookup::Fine) learn(body, utc);
    failures = last == Lookup::Fine ? 0 : failures + 1;
    next = now + (last == Lookup::Fine ? EVERY : failures == 1 ? SOON : LATER);
    if (last != Lookup::Fine) board::log("weather: check failed, %d", (int)last);
    tellPages = true;
    return;
  }
  if (!station.ready() || !reached(now, next) || (last == Lookup::WrongPassword && failures)) return;   // the same password won't work next time
  if (finger.down || control.active() || board::link().passkey) return;   // Wi-Fi and Bluetooth share a radio
  if (cardFault) return;                   // its medicine fills the card again, which takes the same memory
  board::log("weather: checking");
  last = Lookup::Busy;
  tellPages = true;
  saveMemory(true);
  board::lookUp(station.network, station.password, FORECAST_HOST, forecastPath(station.lat, station.lon));
}

bool hasWeather() { return forecast.at(board::localTime()); }

Sky skyNow() {
  const Forecast::Hour* h = forecast.at(board::localTime());
  return h ? h->sky : Sky::Unknown;
}

std::string weatherToday() {
  const Forecast::Day* d = today.known() ? forecast.on(today.number) : nullptr;
  if (!d) return "";
  char text[64];
  char rain[24] = "";
  if (d->wet >= 30 && d->sky != Sky::Snow) snprintf(rain, sizeof(rain), "%s%d%%", d->sky == Sky::Rain ? " " : ", rain ", d->wet);
  const bool wet = d->sky == Sky::Rain;
  snprintf(text, sizeof(text), "%s%s, %d to %d%s%s", skyName(d->sky), wet ? rain : "", shown(d->low), shown(d->high), unit(), wet ? "" : rain);
  return text;
}

void showWeather() {
  const int64_t now = board::localTime();
  const Forecast::Hour* h = forecast.at(now);
  if (!h) return;
  char text[64];
  snprintf(text, sizeof(text), "%s, %d%s", skyName(h->sky), shown(h->warm), unit());
  title(text);
  std::string place[1];
  g().setFont(&fonts::DejaVu12);
  wrap(station.place, 212, place, 1);
  words(place[0].c_str(), 14, 40, SOFT);
  g().fillRect(14, 62, 212, 2, INK);
  int y = 76;
  for (int i = 1; i <= 4; i++, y += 22) {   // every other hour
    const int64_t then = now / 3600 * 3600 + i * 2 * 3600;
    const Forecast::Hour* soon = forecast.at(then);
    if (!soon) break;
    snprintf(text, sizeof(text), "%02d:00", (int)(then % 86400 / 3600));
    words(text, 14, y, SOFT);
    words(skyName(soon->sky), 80, y, INK);
    snprintf(text, sizeof(text), "%d%s", shown(soon->warm), unit());
    words(text, 176, y, INK);
  }
  y += 6;
  for (int i = 0; i < 2; i++) {
    const Forecast::Day* d = forecast.on(now / 86400 + i);
    if (!d) continue;
    words(i ? "Tomorrow" : "Today", 14, y, SOFT);
    snprintf(text, sizeof(text), "%s, %d to %d%s", skyName(d->sky), shown(d->low), shown(d->high), unit());
    words(text, 90, y, INK);
    snprintf(text, sizeof(text), "%d%% chance of rain", d->wet);
    if (d->wet >= 10 && d->sky != Sky::Snow) words(text, 90, y + 17, SOFT);
    y += 38;
  }
  button(12, 280, 216, 34, "Close");
  PageWait page(MINUTE);
  board::Point p;
  while (page.touch(p))
    if (p.y >= 274) return;
}

}  // namespace pet
