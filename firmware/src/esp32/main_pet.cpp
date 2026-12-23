#include <Arduino.h>

#include "../board.h"
#include "../pet/pet.h"
#include "../pet/pets.h"

void setup() {
  board::begin();
  board::beginLink(pet::nameAtStart());
}

void loop() { runPet(); }
