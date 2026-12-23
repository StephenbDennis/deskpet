// The day's tasks: up to five, each a sticky note on the pet's wall.
#pragma once
#include <stdint.h>

#include <string>
#include <vector>

struct Task {
  int id;
  bool done;
  std::string text;
};

class Tasks {
 public:
  static constexpr size_t MOST = 5, LONGEST = 40;

  int add(const std::string& text);      // returns its id, or 0 if the wall is full
  bool remove(int id);
  bool setDone(int id, bool done);       // true if that changed anything
  void clearDone();                      // for a new day; open tasks stay, without comment
  int open() const;
  const std::vector<Task>& all() const { return list_; }

  std::string save() const;
  void load(const std::string& text);

 private:
  std::vector<Task> list_;
  int lastId_ = 0;
};
