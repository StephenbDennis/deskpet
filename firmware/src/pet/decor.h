// What changes with the time of year: the view from the windows, the pet's hat, and
// the decorations on a birthday.
#pragma once
#include "scene.h"

namespace pet {

void drawOutside(Room shown, bool night);   // over the window that is part of the room
bool overWindow(Room shown, board::Point p);
Outfit dressed();                           // what the pet has on today

// A birthday
bool party();
void followParty(uint32_t now);             // the first touch of the day starts it
void tapCake(uint32_t now);                 // blows the candle out, or lights it again
void drawBunting();
void drawCake();
void celebrate(uint32_t now);   // with confetti
void drawConfetti();                        // over everything, for a moment
constexpr Area CAKE_AREA = {41, 56, 19, 24};

// The morning paper lies on the floor for a few hours after quiet hours, until it is read
bool paperHere();
void followPaper();
void drawPaper();
void showPaper();                           // the day at a glance
constexpr Area PAPER_AREA = {0, 64, 19, 16};

}  // namespace pet
