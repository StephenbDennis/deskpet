// What the parts of the pet share. One pet, one screen, so these are plain globals.
#pragma once
#include <string>

#include "../canvas.h"
#include "../input.h"
#include "../name.h"
#include "ballgame.h"
#include "calendar.h"
#include "countdown.h"
#include "glow.h"
#include "growth.h"
#include "mood.h"
#include "reminders.h"
#include "settings_page.h"
#include "tasks.h"

namespace pet {

constexpr uint32_t MINUTE = 60000, HOUR = 60 * MINUTE;
constexpr int64_t REAL_DATE = 1700000000;    // a clock set by hand has no date and reads far below this
constexpr uint32_t PAPER = 0xFDF3E3, INK = 0x3A261C, SOFT = 0x8A6A52, BUTTON = 0xF0A63C;

enum class Room : uint8_t { Bedroom, Living, Desk, Playroom, Workshop };   // from left to right
constexpr int ROOMS = 5;

extern std::string chosenName;   // empty until someone picks one
std::string petName();
void setName(const std::string& name);

enum class Animal : uint8_t { Owl, Fox, Dragon, Fairy };
constexpr int ANIMALS = 4;
extern Animal animal;
extern bool animalChosen;        // somebody picked one, even if it was the owl
const char* animalName(Animal a);
void become(Animal a);           // everything but its looks stays the same

extern Canvas canvas;
extern MoodEngine mood;
extern Settings settings;
extern Finger finger;
extern BootButton boot;
extern World world;
extern Reminders reminders;
extern Tasks tasks;
extern Countdown timer;
extern BallGame game;
extern Growth growth;

extern Date today;
extern Room room;            // the one on screen
extern uint32_t roomSince;
extern bool lampLit;
extern int treats;           // earned, not yet eaten
extern uint32_t ateAt;       // when the pet last got a treat, or 0
extern int card;             // id of the reminder on screen, TIMER_CARD, or 0
constexpr int TIMER_CARD = -1, QUESTION_CARD = -2, FOCUS_CARD = -3, HANDS_CARD = -4, INTRO_CARD = -5, STRETCH_CARD = -6;   // and the parts of a stretch below that
enum class Outfit : uint8_t { None, Scarf, Hat, Crown, Season, Wreath, SunHat, Acorn, Bobble, PartyHat };   // the last five come with the date
extern Outfit outfit;        // what someone chose
extern int found;            // the gift the pet is wondering about, or -1
extern uint32_t askedAt;     // when the pet asked about it, or 0
extern bool cardFault;       // the memory card stopped working, which makes the pet unwell
extern bool tellPages;       // something changed that the web page shows
extern bool screenOn;
extern bool silenced;        // BOOT was pressed: no LED or sound for an hour
extern uint32_t lastFinger;  // the last touch on a lit screen, or 0

uint32_t randomBelow(uint32_t n);
int pace();                  // for everything the pet starts by itself: 100 is the usual time between, 0 is never
uint32_t paced(uint32_t ms); // that long at the usual pace
inline bool reached(uint32_t now, uint32_t time) { return (int32_t)(now - time) >= 0; }
inline bool isAsleep() { return mood.mood() == Mood::Asleep; }
bool focusing();             // a focus session is running
inline Room homeRoom() { return isAsleep() ? Room::Bedroom : focusing() ? Room::Desk : Room::Living; }
bool hiding();               // in a game of hide and seek
bool away();                 // on the computer, see hop.h
inline bool elsewhere() { return hiding() || away(); }
inline bool petIn(Room r) { return !elsewhere() && (!isAsleep() || r == Room::Bedroom); }   // asleep, the pet stays in bed

void gotSomethingDone(bool lastOfTheDay);   // earns a treat and cheers the pet up
void kind(int points);       // time well spent together
void treated(Nature n, int points);
void saveGrowth();
bool owns(Outfit o);
void wear(Outfit o);
void playWith(Toy t);
void hush();                 // no LED or sound for an hour
void answerPages();          // handles messages from the web page

}  // namespace pet
