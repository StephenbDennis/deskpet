#include <Arduino.h>

#include "../board.h"
#include "../name.h"
#include "../pet/pet.h"

void setup() {
  board::begin();
  std::string name = cleanName(board::loadText("name"));
  board::beginLink(name.empty() ? UNNAMED : name);
}

void loop() { runPet(); }
