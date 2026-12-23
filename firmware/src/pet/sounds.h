// What the pet says, and when the pet may say it.
//
// The pet only makes a sound in answer to a touch, when a timer you set runs out, or for
// an important reminder that has waited a while. In quiet hours there is no sound at all.
#pragma once
#include "state.h"

namespace pet {

enum class Sound : uint8_t {
  Chirp, Coo, Giggle, Hmph, Squeak, Crunch, Boop, Catch, Whoosh, Juggle, Poof, Whee, Land, Wobble, Peekaboo, Wonder, Tada, Goodnight, Timer, Knock, Birthday,
};
constexpr int SOUNDS = 21;
const char* soundName(Sound s);
const Note* notesOf(Sound s, int& count);

void say(Sound s);         // in answer to a touch; silent if nobody touched the pet just now
void announce(Sound s);    // for timers and important reminders
void tryOut(Sound s);      // for choosing a volume, whatever the hour
void sayMood(Mood m);      // whatever suits a change of mood

}  // namespace pet
