#include <Arduino.h>

#include "../board.h"
#include "../boardtest/boardtest.h"

void setup() {
  board::begin();
  runChecks();
}

void loop() {
  if (showSummary()) meetPet();
  else runChecks();
}
