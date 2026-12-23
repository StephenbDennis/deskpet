#include "pets.h"

#include "../board.h"
#include "hands.h"
#include "hiding.h"
#include "hop.h"

namespace pet {

Intro introWanted = Intro::None;

namespace {

int out = 0;   // which one is; also while there is none

std::string keyOf(const char* key, int i) {   // the first pet's are as they were when there was only one
  std::string name = key;
  if (i) name += (char)('0' + i);
  return name;
}

int animalOf(int i) {   // or -1
  int kind = board::loadNumber(keyOf("animal", i).c_str(), -1);
  return kind >= 0 && kind < ANIMALS ? kind : -1;
}

int otherThan(int i) {   // someone who could come out instead, or -1
  for (int k = 0; k < MOST_PETS; k++)
    if (k != i && animalOf(k) >= 0) return k;
  return -1;
}

void clear(int i) {
  for (const char* key : {"name", "growth"}) board::saveText(keyOf(key, i).c_str(), "");
  board::saveNumber(keyOf("outfit", i).c_str(), (int)Outfit::Season);
  board::saveNumber(keyOf("toy", i).c_str(), 0);
}

void comeHome() {   // from wherever the one before was
  leaveTag("another pet comes out");
  hopHome("another pet comes out");
  comeOut("another pet comes out");
  endHands("another pet comes out");
  found = -1;
  askedAt = 0;
}

void bringOut(int i) {
  comeHome();
  board::saveNumber("pet", i);   // this alone decides who is out
  loadPet();
  board::setName(petName());
  board::log("%s the %s comes out", petName().c_str(), animalName(animal));
  changeLooks();
  mood.praise(world.now);
  tellPages = true;
}

}  // namespace

std::string mine(const char* key) { return keyOf(key, out); }

std::string nameAtStart() {
  std::string name = cleanName(board::loadText(keyOf("name", board::loadNumber("pet", 0)).c_str()));
  return name.empty() ? UNNAMED : name;
}

void loadPet() {
  out = board::loadNumber("pet", 0);
  if (out < 0 || out >= MOST_PETS) out = 0;
  if (animalOf(out) < 0 && otherThan(out) >= 0) out = otherThan(out);
  const int kind = animalOf(out);
  animalChosen = kind >= 0;
  animal = animalChosen ? (Animal)kind : Animal::Owl;
  chosenName = cleanName(board::loadText(mine("name").c_str()));
  growth = Growth();
  growth.load(board::loadText(mine("growth").c_str()));
  mood.setNature(growth.nature());
  const int worn = board::loadNumber(mine("outfit").c_str(), (int)Outfit::Season), toy = board::loadNumber(mine("toy").c_str(), 0);
  outfit = worn >= 0 && worn <= (int)Outfit::Season && owns((Outfit)worn) ? (Outfit)worn : Outfit::None;
  game.setToy((toy == 1 && growth.has(Gift::StarBall)) || (toy == 2 && growth.has(Gift::Plane)) ? (Toy)toy : Toy::Ball);
}

Resident residentAt(int i) {
  Resident r;
  if (animalOf(i) < 0) return r;
  r.here = true;
  r.out = animalChosen && i == out;
  r.animal = (Animal)animalOf(i);
  r.name = cleanName(board::loadText(keyOf("name", i).c_str()));
  Growth its;
  its.load(board::loadText(keyOf("growth", i).c_str()));
  r.days = its.days();
  return r;
}

int petsHere() {
  int n = 0;
  for (int i = 0; i < MOST_PETS; i++) n += animalOf(i) >= 0;
  return n;
}

bool adopt(Animal a, const std::string& name) {
  int i = 0;
  while (i < MOST_PETS && animalOf(i) >= 0) i++;
  if (i == MOST_PETS) return false;
  if (animalChosen || i != out) clear(i);   // or it is the one that stood in, whose days count
  board::saveText(keyOf("name", i).c_str(), name);
  board::saveNumber(keyOf("animal", i).c_str(), (int)a);   // and with this it lives here
  board::log("a new %s, %d here", animalName(a), petsHere());
  bringOut(i);
  return true;
}

void callPet(int i) {
  if (i < 0 || i >= MOST_PETS || animalOf(i) < 0 || (animalChosen && i == out)) return;
  bringOut(i);
}

void sendOff(int i) {
  if (i < 0 || i >= MOST_PETS || animalOf(i) < 0) return;
  const bool wasOut = animalChosen && i == out;
  const int next = otherThan(i);
  if (wasOut && next >= 0) bringOut(next);
  board::saveNumber(keyOf("animal", i).c_str(), -1);
  clear(i);
  board::log("a pet moves out, %d here", petsHere());
  tellPages = true;
  if (next >= 0) return;
  comeHome();
  board::saveNumber("pet", 0);
  loadPet();
  board::setName(petName());
  introWanted = Intro::Parcel;
}

}  // namespace pet
