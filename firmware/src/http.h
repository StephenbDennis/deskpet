// Reads the answer to a web request.
#pragma once
#include <stdio.h>
#include <string.h>

#include <string>

#include "pet/calendar.h"

// "Wed, 23 Dec 2026 01:43:32 GMT" in seconds since 1970, or -1.
inline int64_t httpDate(const char* text) {
  int day, year, hour, minute, second;
  char name[4] = "";
  if (sscanf(text, "%*3s, %d %3s %d %d:%d:%d", &day, name, &year, &hour, &minute, &second) != 6) return -1;
  static const char MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char* at = strlen(name) == 3 ? strstr(MONTHS, name) : nullptr;
  if (!at || (at - MONTHS) % 3 || year < 1970 || year > 2100 || day < 1 || day > 31) return -1;
  int64_t days = day - 1;
  for (int y = 1970; y < year; y++) days += 365 + isLeap(y);
  for (int m = 1; m <= (at - MONTHS) / 3; m++) days += daysIn(m, year);
  return ((days * 24 + hour) * 60 + minute) * 60 + second;
}

// Splits a whole answer. Returns false unless it is a complete "200 OK".
inline bool readAnswer(const std::string& raw, std::string& body, int64_t& utc) {
  int status = 0;
  size_t end = raw.find("\r\n\r\n");
  if (end == std::string::npos || sscanf(raw.c_str(), "HTTP/%*d.%*d %d", &status) != 1 || status != 200) return false;
  size_t date = raw.find("\r\nDate: ");
  if (date == std::string::npos || date > end) date = raw.find("\r\ndate: ");
  utc = date < end ? httpDate(raw.c_str() + date + 8) : -1;
  body = raw.substr(end + 4);
  return !body.empty();
}
