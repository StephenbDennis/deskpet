// Draws the pet in whichever room is on screen.
#pragma once
#include "state.h"

namespace pet {

constexpr int CARD_ROWS = 48;   // while a card is up, the pet stands on it, this many cells down

void installArt();              // puts the animations on the memory card, or uses the built-in ones
void drawScene(bool everything = false);
void changeLooks();             // The pet has become another animal, in a puff of smoke
void saveMemory(bool on);       // While it is on, the built-in pictures do instead of those on the card
void drawPortrait(Animal a, int x, int y);   // straight to the screen, 80 pixels wide and high
void paint(const Picture& p, int x, int y, int scale);   // also straight to the screen
void lookToward(int x, int y, uint32_t lasts);           // -1, 0 or 1 each way
board::Point looksToward();                              // now, for testing
enum class Parcel : uint8_t { None, Closed, Open };
void showParcel(Parcel p);      // instead of the pet, or around it
void walkIn(Room r, int from);  // The pet follows you to a room, from the left (-1) or right (1)
int petX();
void placePet(int x);

enum class Trick : uint8_t { None, Wave, Twirl, Somersault, Juggling, Vanishing, Dizzy };   // dizzy isn't really a trick
constexpr int TRICKS = 7;
void perform(Trick t);
bool performing();
bool cheerful();                // in the mood for tricks

void drawHead(int x, int y, bool blink);   // the pet, wherever that is, as it peeks out

bool lift();                    // a finger picks the pet up; false if the pet would rather not
void carry(board::Point p);
void letGo();                   // and the pet flutters down
bool justLanded();
board::Point petCentre();     // in pixels

// Things you can touch, in cells
struct Area {
  int x, y, w, h;
  bool has(board::Point p) const { return p.x / 4 >= x && p.x / 4 < x + w && p.y / 4 >= y && p.y / 4 < y + h; }
};
constexpr Area NOTES_AREA = {42, 0, 18, 38}, CLIPBOARD_AREA = {0, 59, 17, 21}, HOURGLASS_AREA = {42, 44, 18, 20},
               JAR_AREA = {0, 34, 17, 24}, LAMP_AREA = {45, 36, 15, 28}, TOYS_AREA = {44, 48, 16, 24}, CLOCK_AREA = {18, 70, 28, 10},
               RADIO_AREA = {0, 4, 21, 18}, PANEL_AREA = {39, 2, 21, 25}, COMPUTER_AREA = {39, 40, 21, 32};

}  // namespace pet
