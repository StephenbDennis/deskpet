// The real weather in the pet's windows, looked up over Wi-Fi four times a day once the
// owner has given it a network and a place on the web page.
#pragma once
#include <ArduinoJson.h>

#include "forecast.h"
#include "scene.h"

namespace pet {

void loadWeather();
void followWeather(uint32_t now);
const char* setWeather(JsonObject wanted);   // from the web page; returns what is wrong with it, or null
void tellWeather(JsonObject pet);            // everything but the password

bool hasWeather();                           // a forecast that is still good
Sky skyNow();
std::string weatherToday();                  // in a few words, with ^ for a degree sign, or empty
void showWeather();

}  // namespace pet
