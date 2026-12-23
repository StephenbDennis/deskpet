#pragma once
#include "../input.h"
#include "glow.h"

// Opened by swiping down from the top edge. Closes itself when left alone.
void showSettings(Settings& s, Finger& finger, BootButton& boot);
void loadSettings(Settings& s);
void saveSettings(const Settings& s, const Settings& before);   // stores only what changed

int clockMinutes();   // minutes since midnight, or -1 until the clock is set
