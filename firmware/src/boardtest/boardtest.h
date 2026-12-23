#pragma once

enum class State { Untested, Ok, Problem, Skipped };

struct Result {
  const char* name;
  State state;
  char note[28];
};

enum Check { TOUCH, COLOURS, LED, BRIGHTNESS, LIGHT, SD_CARD, BOOT, SPEED, CHECKS };
extern Result results[CHECKS];

void runChecks();     // walks through every check once
bool showSummary();   // true for "Meet the pet", false for "Test again"
void meetPet();     // runs until BOOT is pressed
