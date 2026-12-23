// Works out how bright the screen and LED may be. The limits come first (time of
// day, room light, battery saver), and the mood then uses a share of what is left.
#pragma once
#include "mood.h"

struct Settings {
  int brightness = 100;   // percent, 10 to 100
  int volume = 40;        // percent, 0 for silence
  bool led = true;
  bool saver = false;     // battery saver: half brightness, and the screen rests when unused
  int quietFrom = 22 * 60 + 30, quietTo = 7 * 60;
  int alarm = -1;         // sunrise alarm, in minutes since midnight, or -1 for none
  bool signs = true;      // a sign after 3 hours at the computer, and at bedtime
  int forward = 0;        // what the pet starts unasked: nothing, a wave now and then, or invitations to play
};

struct Colour {
  uint8_t r, g, b;
};

// The most light allowed right now, as a percentage.
int lightLimit(const World& w, Phase phase, const Settings& s);

// How far the sunrise has got: 0 to 1000 over the 10 minutes before the alarm, then
// 1000 for 10 minutes. `seconds` is the time of day.
int sunrise(int seconds, int alarm);
Colour sunriseColour(int dawn, const Settings& s);   // from deep amber to warm white

// Backlight level from 0 (off) to 255. `untouched` is the time since the last touch.
int screenLevel(const World& w, const MoodEngine& e, const Settings& s, uint32_t untouched);

Colour ledColour(const World& w, const MoodEngine& e, const Settings& s);
Colour controlColour(const World& w, const MoodEngine& e, const Settings& s);    // steady purple: a page is controlling the computer
Colour reminderColour(const World& w, const MoodEngine& e, const Settings& s);   // two slow cyan beats
