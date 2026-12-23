// What the pet dreams of at night, and what it makes while it daydreams. A stroke or a tap
// shows it to whoever is curious. Neither ever asks for that.
#pragma once
#include "state.h"

namespace pet {

enum class Dream : uint8_t { Ball, Cookie, Heart, Plane, StarBall, Letter, Box, Hands, Trophy, Hourglass, Music };
constexpr int DREAMS = 11;

void remember(Dream d);           // it happened today, so the pet may dream of it
void peekAtDream(uint32_t now);
void followDreams();
void drawDream();                 // in the Bedroom

void showMade(uint32_t now);      // what the daydream was about
bool showsMade();
void drawMade(int x, int floor, bool behind);   // behind the pet, or in front of it

}  // namespace pet
