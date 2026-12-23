// Rock, paper, scissors, on a card in the Playroom. The first to win 3 rounds wins.
//
// The pet has a tell: while it waits, it can't help peeking at the hand it is about to play.
#pragma once
#include "scene.h"

namespace pet {

constexpr Area HANDS_AREA = {2, 5, 23, 24};   // the poster in the Playroom, which starts a game

void startHands(uint32_t now);
bool playingHands();
void showHands();                 // draws the card
void tapHands(board::Point p);    // somewhere on that card
void followHands(uint32_t now);
void endHands(const char* why);
int handsBeat();                  // how high the pet hops while it counts, in cells
void drawHand(int x, int floor);  // the pet's own

}  // namespace pet
