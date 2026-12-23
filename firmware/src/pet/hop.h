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
int hopState();                        // 0 not invited, 1 in the window, 2 elsewhere for a moment
void patOnComputer(uint32_t now);

// Cursor tag, for which it leaves its room or the window and plays in the page's field
void joinTag(uint32_t now);
void stayInTag(uint32_t now);          // still playing, which the page says every 8 seconds
void leaveTag(const char* why);
bool inField();

// The cursor, which the pet only pulls while it is inside that window
void pullCursor(float x, float y);     // the way to a spot in the window, in pixels
void releaseCursor();
bool pulling();

bool signHas(board::Point p);          // "back soon"
void drawBackSoon(Room shown);

}  // namespace pet
