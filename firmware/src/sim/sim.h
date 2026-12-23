// Runs the firmware on a PC with scripted fingers instead of real ones.
#pragma once
#include <string>
#include <vector>

namespace sim {

struct Step {
  enum Kind { Tap, Hold, Stroke, Rub, Drag, Carry, Circle, Boot, Wait, Skip, Shot, Light, Command, Pairing, Computer, Card, Caps, Wifi } kind;
  int x = 0, y = 0;     // x is also the sensor reading, the pairing code, or whether a computer or card is there
  int ms = 0;
  std::string name;     // picture name, the text of a message, or what a web service answers
  int x2 = 0, y2 = 0;   // where a Drag or Carry ends
};

struct Body {   // which parts of the pretend board work
  bool touchChip = true, sdCard = true;
  std::string card;     // folder that stands in for the SD card
};

struct ScriptEnded {};   // thrown from board::wait() when the steps run out

// Keeps going after the steps run out, passing messages between the pet and
// standard input and output. Lines like "!tap 120 200" or "!skip 60" (seconds)
// or "!shot name" become steps.
void serve();

void start(const Body& body, const std::vector<Step>& steps, const std::string& folder);
int count(const std::string& text);            // log lines with this text since start()
bool logged(const std::string& text);         // whether a log line had this text since start()
std::string since(const std::string& text);   // the log after this first appeared, or nothing
std::vector<std::string> moods();             // moods logged since start(), in order
std::string lastTold();                       // the latest message sent to the web page
int backlight();
int ledLight();                               // the three LED colours added up
int mostBlue();                               // the bluest the LED has been since start()
float loudest();                              // the most the speaker has moved since start(), 0 to 1
int saved(const std::string& key, int fallback);

struct Pc {   // what the pet's mouse and keys have done to the pretend computer
  int x = 0, y = 0, wheel = 0, moves = 0;
  bool left = false, right = false;
  int key = 0, media = 0;     // held down now
  bool lost = false;          // The pet hung up
};
const Pc& pc();
void failSends(int n);        // Bluetooth has no room for the next n reports; call after start()
void onStep(void (*f)(size_t step));   // called as each step begins, until the next start()
bool everTold(const std::string& message);   // whether the web page got exactly this
bool everToldAbout(const std::string& text);   // or anything with this in it
std::string savedText(const std::string& key);

}  // namespace sim
