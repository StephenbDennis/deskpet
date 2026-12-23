// The weather for the next 12 hours and two days, as Open-Meteo describes it.
#pragma once
#include <stdint.h>

#include <string>

enum class Sky : uint8_t { Unknown, Clear, Cloudy, Fog, Rain, Snow, Storm };

inline Sky skyOf(int code) {   // a WMO weather code
  if (code < 0 || code > 99) return Sky::Unknown;
  if (code <= 2) return Sky::Clear;
  if (code == 3) return Sky::Cloudy;
  if (code == 45 || code == 48) return Sky::Fog;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return Sky::Snow;
  if (code >= 95) return Sky::Storm;
  return code >= 51 ? Sky::Rain : Sky::Cloudy;
}

const char* skyName(Sky s);

struct Forecast {
  static constexpr int HOURS = 12, DAYS = 2;
  struct Hour {
    Sky sky;
    int warm;               // in tenths of a degree Celsius, like every temperature here
  } hours[HOURS];
  struct Day {
    int number;             // days since 1970, as in calendar.h
    Sky sky;
    int low, high, wet;     // wet is the chance of rain, in percent
  } days[DAYS];
  int64_t from = 0;         // when the first hour starts, in local time; 0 while nothing is known
  int offset = 0;           // of local time from UTC, in seconds

  bool read(const std::string& json);          // false, and no change, if it isn't a forecast
  const Hour* at(int64_t local) const {
    int64_t i = local >= from ? (local - from) / 3600 : -1;
    return from && i >= 0 && i < HOURS ? &hours[i] : nullptr;
  }
  const Day* on(int number) const {
    for (const Day& d : days)
      if (from && d.number == number) return &d;
    return nullptr;
  }
};

// Where to ask, and what for. The place is in tenths of a degree, about 10 km.
constexpr const char* FORECAST_HOST = "api.open-meteo.com";
std::string forecastPath(int lat, int lon);
