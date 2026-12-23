#include "forecast.h"

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

const char* skyName(Sky s) {
  static const char* const NAMES[] = {"Unknown", "Clear", "Cloudy", "Foggy", "Rain", "Snow", "Storms"};
  return NAMES[(int)s];
}

bool Forecast::read(const std::string& json) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return false;
  JsonArray time = doc["hourly"]["time"], warm = doc["hourly"]["temperature_2m"], code = doc["hourly"]["weather_code"];
  JsonArray day = doc["daily"]["time"], sky = doc["daily"]["weather_code"], low = doc["daily"]["temperature_2m_min"], high = doc["daily"]["temperature_2m_max"], wet = doc["daily"]["precipitation_probability_max"];
  if (time.size() < HOURS || warm.size() < HOURS || code.size() < HOURS || day.size() < DAYS || sky.size() < DAYS || low.size() < DAYS || high.size() < DAYS) return false;
  if (!time[0].is<int64_t>() || !doc["utc_offset_seconds"].is<int>()) return false;
  auto tenths = [](JsonVariant v) { return (int)lroundf((v | 0.0f) * 10); };
  offset = doc["utc_offset_seconds"];
  from = time[0].as<int64_t>() + offset;
  for (int i = 0; i < HOURS; i++) hours[i] = {skyOf(code[i] | -1), tenths(warm[i])};
  for (int i = 0; i < DAYS; i++) days[i] = {(int)((day[i].as<int64_t>() + offset) / 86400), skyOf(sky[i] | -1), tenths(low[i]), tenths(high[i]), wet[i] | 0};
  return true;
}

std::string forecastPath(int lat, int lon) {
  char at[64];
  snprintf(at, sizeof(at), "?latitude=%s%d.%d&longitude=%s%d.%d", lat < 0 ? "-" : "", abs(lat) / 10, abs(lat) % 10, lon < 0 ? "-" : "", abs(lon) / 10, abs(lon) % 10);
  return std::string("/v1/forecast") + at +
         "&hourly=temperature_2m,weather_code&forecast_hours=12&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
         "&forecast_days=2&timezone=auto&timeformat=unixtime";
}
