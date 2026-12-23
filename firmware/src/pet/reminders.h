// Keeps the reminders and decides when each one is due. Like the mood, it only
// sees the time, so it can be tested without a screen.
#pragma once
#include <stdint.h>

#include <string>
#include <vector>

enum class Repeat : uint8_t { Once, Daily, Weekdays };

struct Reminder {
  int id;
  int64_t at;            // local time in seconds since 1970
  Repeat repeat;
  bool important;
  std::string text;
};

// The next time the clock shows this many minutes past midnight, on a day that suits.
int64_t firstTime(int minutes, Repeat repeat, int64_t now);

class Reminders {
 public:
  static constexpr size_t MOST = 20, LONGEST = 60;

  int add(Reminder r);                       // returns its id, or 0 if the list is full
  bool remove(int id);
  const std::vector<Reminder>& all() const { return list_; }

  // The reminder asking for attention now, or null. During quiet hours only
  // important ones ask; the others wait until morning.
  const Reminder* due(int64_t now, bool quiet) const;
  int64_t dueSince(int64_t now) const;       // how long, in seconds, the current one has been asking
  void track(int64_t now, bool quiet);       // call regularly; notes when asking starts

  void done(int64_t now);                    // repeating ones move on to their next time
  void snooze(int64_t now);                  // asks again in 10 minutes

  std::string save() const;
  void load(const std::string& text);

 private:
  std::vector<Reminder> list_;   // in order of time
  int lastId_ = 0, asking_ = 0, snoozed_ = 0;
  int64_t askingSince_ = 0, snoozedUntil_ = 0;
  void sort();
};
