// Dates, and what they mean to the pet: the season, and whether it is a birthday.
#pragma once
#include <stdint.h>

struct Date {
  int day = 0, month = 0, year = 0;   // all 0 while the date is unknown
  int weekday = 0;                    // 0 is Sunday
  int number = 0;                     // days since 1970
  bool known() const { return month != 0; }
};

inline bool isLeap(int year) { return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0; }

inline int daysIn(int month, int year) { return month == 2 ? 28 + isLeap(year) : 30 + (month + month / 8) % 2; }

inline Date dateOf(int64_t seconds) {
  Date d;
  int left = d.number = seconds / 86400;
  d.weekday = (left + 4) % 7;   // 1 January 1970 was a Thursday
  d.year = 1970;
  while (left >= 365 + isLeap(d.year)) left -= 365 + isLeap(d.year++);
  d.month = 1;
  while (left >= daysIn(d.month, d.year)) left -= daysIn(d.month++, d.year);
  d.day = left + 1;
  return d;
}

enum class Season : uint8_t { Spring, Summer, Autumn, Winter };

// Whole months, so that spring in the north is March to May.
inline Season seasonOf(int month, bool south) { return (Season)(((month + 9) / 3 + (south ? 2 : 0)) % 4); }

// A birthday is kept as month * 100 + day, or 0 for none. One on 29 February is
// celebrated a day early in other years.
inline bool isBirthday(const Date& d, int birthday) {
  if (!birthday || !d.known()) return false;
  if (birthday == 229 && !isLeap(d.year)) birthday = 228;
  return d.month * 100 + d.day == birthday;
}
inline bool validBirthday(int b) { return b == 0 || (b / 100 >= 1 && b / 100 <= 12 && b % 100 >= 1 && b % 100 <= daysIn(b / 100, 2000)); }
