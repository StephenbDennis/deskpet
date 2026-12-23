// Hide and seek: the pet hides in one of its rooms, or on the web page if one is open.
//
// Nothing depends on finding it. It comes back by itself when nobody is looking, when
// something else needs it, or after 3 minutes, which counts as winning.
#pragma once
#include "scene.h"

namespace pet {

constexpr Area BOX_AREA = {44, 68, 16, 12};   // in the Playroom; starts the game, or gives up
constexpr int PLACES = 7;                      // to hide in the rooms

void startHiding(uint32_t now);
void hideIn(int place, uint32_t now);         // for testing
bool hidesOnPage();                           // or would like to
void pageHosts();                             // an open page has answered that it may
bool hiddenAt(board::Point p);                // whether a tap there finds it
void findPet(uint32_t now);
void comeOut(const char* why);
void followHiding(uint32_t now);
void drawHidden(Room shown);

}  // namespace pet
