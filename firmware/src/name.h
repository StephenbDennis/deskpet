// The pet's name. Whoever owns it picks one on the web page; until then it is Deskpet.
#pragma once
#include <string>

constexpr char UNNAMED[] = "Deskpet";
constexpr size_t LONGEST_NAME = 12;   // so that it fits on the screen

// Keeps what the pet's font can show, without spaces at the ends.
inline std::string cleanName(const std::string& text) {
  std::string name;
  for (char c : text) {
    if (c < ' ' || c > '~') continue;
    if (c == ' ' && (name.empty() || name.back() == ' ')) continue;
    if (name.size() < LONGEST_NAME) name += c;
  }
  while (!name.empty() && name.back() == ' ') name.pop_back();
  return name;
}
