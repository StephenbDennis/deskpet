// A visit to the computer. The web page opens a small window there with the pet in it,
// and meanwhile a sign stands in the pet's room. Anything that needs the pet brings it
// home for a while, and a tap on the sign brings it home for good.
#pragma once
#include "scene.h"

namespace pet {

void hopOver(uint32_t now);            // the window has opened
void hopOn(uint32_t now);              // and is still there, which the page says twice a minute
void hopHome(const char* why);
void followHop(uint32_t now);
int hopState();                        // 0 at home, 1 on the computer, 2 at home for a moment
void patOnComputer(uint32_t now);

bool signHas(board::Point p);          // "back soon"
void drawBackSoon(Room shown);

}  // namespace pet
