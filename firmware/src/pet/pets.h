// Up to three pets live here. One is out at a time, and the others rest until somebody
// calls them. Each has its own name, looks, days together, nature, clothes and toy; the
// tasks, reminders, treats and settings belong to the house.
#pragma once
#include "state.h"

namespace pet {

constexpr int MOST_PETS = 3;

struct Resident {
  bool here = false;
  bool out = false;
  Animal animal = Animal::Owl;
  std::string name;   // shown as it is, even if nobody has picked one
  int days = 0;
};
Resident residentAt(int i);
int petsHere();

std::string mine(const char* key);   // where the pet that is out keeps something
std::string nameAtStart();           // before anything else is loaded
void loadPet();                      // whoever was out last

bool adopt(Animal a, const std::string& name);   // it comes out at once; false if there is no room
void callPet(int i);
void sendOff(int i);                 // for good. Without any pet, the next one is introduced

void startFresh();                   // forgets everything and everybody, and switches off and on. The next thing is a parcel

enum class Intro : uint8_t { None, Parcel, Hello };
extern Intro introWanted;            // as soon as the screen is free: the whole of it, or only the greeting

}  // namespace pet
