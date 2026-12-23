// Focus sessions, the break and bedtime signs, and play time.
#pragma once
#include "playtime.h"
#include "signs.h"
#include "state.h"

namespace pet {

extern Countdown focus;
extern int focusMinutes;           // how long the session is, or was
bool focusing();
void startFocus(int minutes);
void endFocus();                   // early, and that's fine
void followFocus(uint32_t now);

extern Sign sign;                  // the one the pet is holding up
extern int stretching;             // which part of the stretch is on, from 1, or 0
constexpr int STRETCHES = 4;
void followSigns(uint32_t now);
void answerSign(uint32_t now);     // a tap on the pet holding it
void nextStretch(uint32_t now);
void stopStretch();

extern PlayTime play;
bool canPlay();
void startPlay();
void stopPlay();                   // lets go of the cursor at once
void followPlay(uint32_t now);

}  // namespace pet
