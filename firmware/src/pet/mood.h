// Decides how the pet feels. It only sees events and the state of the world, so it
// can be tested without a screen.
//
// Being left alone is never an event. With nobody around, the pet is content by day,
// daydreams now and then, and sleeps at night. No bad mood comes from it.
#pragma once
#include <stdint.h>

#include "growth.h"

enum class Mood : uint8_t {
  Content, Happy, Excited, Playful, Mischievous, Curious, Focused, Proud, Loving,
  Sleepy, Asleep, Daydreaming, Wistful, Grumpy, Worried, Startled, Unwell,
};
constexpr int MOODS = 17;
const char* moodName(Mood m);

struct World {
  uint32_t now;    // milliseconds
  int clock;       // minutes since midnight, or -1 if unknown
  int darkness;    // 0 in a bright room to 100 in a dark one
  int quietFrom = 22 * 60 + 30, quietTo = 7 * 60;   // quiet hours, in minutes since midnight
  int dawn = 0;    // how far the sunrise alarm has got, 0 to 1000
  bool capsLock = false;   // on the computer
};

bool isQuiet(const World& w);   // by the clock; false while the time is unknown

enum class Phase { Day, Dusk, Night };

constexpr int EVENING_START = 19 * 60, EVENING_END = 7 * 60;
constexpr uint32_t TURNS_AWAY = 3000;   // a grumpy pet glares this long, then turns around

class MoodEngine {
 public:
  void update(const World& w);

  // Touch
  void touched(uint32_t now) { lastTouch_ = now; }
  void poke(uint32_t now);
  void petted(uint32_t now, int travelled);   // while a finger moves, with its distance so far
  void tickle(uint32_t now);                  // while a finger rubs fast; fun at first
  void hold(uint32_t now);                    // a finger resting still
  bool snack(uint32_t now);                   // makes up a quarrel, or puts off bedtime once an evening; true if it did

  // Events
  void praise(uint32_t now);                  // something got done
  void achieve(uint32_t now);                 // something big got done
  void welcome(uint32_t now);                 // someone came back
  void wake(uint32_t now);                    // the sunrise alarm
  void wonder(uint32_t now) { feel(Mood::Curious, now, 5 * 60000); }    // found something new
  void invite(uint32_t now) { feel(Mood::Playful, now, 2 * 60000); }    // would like to play
  void calm(uint32_t now);                    // the reaction is over
  void setNature(Nature n) { nature_ = n; }
  void setPlaying(bool playing) { playing_ = playing; }   // in the Playroom
  void beginFocus(uint32_t now);              // The pet concentrates until told otherwise
  void endFocus(uint32_t now, bool finished);
  void worry(uint32_t now) { feel(Mood::Worried, now, 60000); }         // holds up a sign
  void setMischief(bool on) { mischief_ = on; }   // while it pulls the cursor
  void setUnwell(bool unwell) { unwell_ = unwell; }   // a fault that needs a person
  void show(Mood m, uint32_t now, uint32_t lasts) { feel(m, now, lasts); }   // for testing

  Mood mood() const { return mood_; }
  bool tickled(uint32_t now) const { return isWithin(700, lastTickle_, now); }
  uint32_t feltFor(uint32_t now) const { return now - since_; }
  Phase phase() const { return phase_; }

 private:
  void feel(Mood m, uint32_t now, uint32_t lasts);   // a reaction, which passes
  void settle(uint32_t now);                         // back to the mood of the hour
  void forgive(uint32_t now);
  void become(Mood m, uint32_t now);
  bool open() const;                                 // in the mood for good news
  Phase phaseOf(const World& w);

  Mood mood_ = Mood::Content;
  Phase phase_ = Phase::Day;
  int clock_ = -1;
  uint32_t since_ = 0, ends_ = 0, lastTouch_ = 0;
  uint32_t perkyUntil_ = 0, bedtime_ = 0;            // after a snack
  int toBedtime_ = 0;                                // minutes, if there is a clock
  bool reacting_ = false, tuckedIn_ = false, snacked_ = false, unwell_ = false, playing_ = false, focusing_ = false, mischief_ = false;
  Nature nature_ = Nature::Easygoing;
  uint32_t tickledSince_ = 0, lastTickle_ = 0;
  int pokes_ = 0;
  uint32_t firstPoke_ = 0;
  bool dark_ = false;
  uint32_t lightChanged_ = 0;
};
