// Drawings that go both ways between the web page and the pet. One from the page comes
// as a letter, which the pet holds until somebody taps it.
#pragma once
#include "doodle.h"
#include "scene.h"

namespace pet {

constexpr int MOST_LETTERS = 3;
constexpr Area BOOK_AREA = {15, 52, 23, 8}, FRAME_AREA = {34, 6, 24, 24};   // on the Desk, and on the Playroom's wall

void loadDoodles();
int letters();                                    // not opened yet
bool holdsLetter();                               // where it can be seen and tapped
const char* receiveDoodle(const std::string& t);  // returns what is wrong with it, or null
void tellDoodle();                                // sends the page what was last drawn on the pet
bool hasPicture();                                // the last one opened hangs in the Playroom
void drawPicture();

void showLetter();                                // the next one waiting, or the one on the wall
void showPad();                                   // for drawing one

}  // namespace pet
