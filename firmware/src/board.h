// What the pet's body can do. src/esp32 implements this on the real board and
// src/sim implements it on a PC.
#pragma once
#include <LovyanGFX.hpp>
#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

#include "synth.h"

namespace board {

struct Point {
  int x, y;
};

struct SdReport {
  bool mounted;       // a card with a readable FAT file system was found
  bool verified;      // a test file read back exactly as written
  uint32_t sizeMB;
  uint32_t readKBs;   // kilobytes a second
};

void begin();
uint32_t now();       // milliseconds since start
uint32_t micros();
void wait(uint32_t ms);
void log(const char* format, ...) __attribute__((format(printf, 1, 2)));

lgfx::LGFXBase& screen();   // 240 x 320, portrait
void backlight(uint8_t level);
void panelColours(bool invert, bool rgb);

bool touchFound();          // whether the touch chip answers right now
bool touch(Point& p);       // true while a finger is on the glass
bool bootPressed();
void led(uint8_t r, uint8_t g, uint8_t b);
bool ledLit();              // what the LED's pins are really doing
// Plays notes on the speaker, in place of anything already playing, and returns at
// once. The notes must stay in memory. Volume is 0 to 100.
void play(const Note* notes, int count, int volume);
int lightSensor();          // rises as the room gets darker: 0 in light, about 800 under a finger

// The local date and time in seconds since 1970, or -1 until it is set. The pet
// knows nothing of time zones: whoever sets the clock sends local time. A clock
// set by hand has no date, and counts from the first day of 1970.
int64_t localTime();
void setLocalTime(int64_t seconds);

struct Link {
  bool computer;       // a computer has the pet paired as its mouse and keyboard
  uint32_t passkey;    // the code to show while something is pairing, otherwise 0
  bool capsLock;       // on the computer
};
void beginLink(const std::string& name);
void setName(const std::string& name);   // as other devices see it
Link link();
std::string linkReport();    // who is connected, for the log
// Messages are lines of text, over Bluetooth or the USB cable. Lines typed over
// USB that don't start with { arrive the same way.
bool receive(std::string& message, bool& fromComputer);   // fromComputer: sent by one that has the pet as its mouse
void send(const std::string& message);   // to every page that has said hello

// The computer's mouse and keys, for pet/control.cpp only. Each reports the whole state,
// so zeros let go. They return false if Bluetooth had no room, and nothing was sent.
bool mouse(int8_t dx, int8_t dy, int8_t wheel, bool left, bool right);
bool keyboard(uint8_t modifiers, uint8_t code);
bool mediaKey(uint16_t code);
void aimAtSender(bool on);   // with two computers, only the one that sent the last such message
void quickLink(bool quick);  // a faster connection, for a smooth cursor
void dropComputer();         // disconnects it, which makes it let go of every key

// Small settings, kept in the chip when the power is off
int loadNumber(const char* key, int fallback);
void saveNumber(const char* key, int value);
std::string loadText(const char* key);
void saveText(const char* key, const std::string& text);   // up to 3900 bytes
void startFresh();   // wipes all of them, and every pairing, and starts again. It doesn't return

// Wi-Fi, which is on only while something is being looked up. The answer comes later.
enum class Lookup : uint8_t { None, Busy, Fine, NoNetwork, WrongPassword, NoAnswer, NoMemory };
void lookUp(const std::string& network, const std::string& password, const std::string& host, const std::string& path);
Lookup lookedUp(std::string& body, int64_t& utc);   // Busy, or how it went, once; utc is the time in seconds, or -1

bool cardReady();
bool retryCard();           // looks for the card again
bool readFile(const char* path, std::vector<uint8_t>& data);   // false if missing or over 64 KB
bool writeFile(const char* path, const std::vector<uint8_t>& data);   // makes the folders too
SdReport checkSd();
uint32_t freeMemory();
uint32_t leastStack();   // bytes of the main program's stack that have never been used

}  // namespace board
