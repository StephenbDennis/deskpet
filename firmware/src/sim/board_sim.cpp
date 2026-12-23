#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <poll.h>
#include <unistd.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>

#include "../http.h"
#include "../board.h"
#include "sim.h"

namespace {

lgfx::LGFX_Sprite picture;
sim::Body body;
std::vector<sim::Step> steps;
std::string folder, journal;
size_t current;
uint32_t clockMs, stepStart;
int backlightNow, ledNow, bluest, lightReading = -1;
float loudestNow;
int64_t clockSetAt = -1, clockBase;
std::vector<std::string> arriving, told;
board::Lookup wifiGives = board::Lookup::NoNetwork;
std::string wifiAnswer;
uint32_t wifiSince = 0;
bool wifiOn = false;
board::Link linkNow = {};
std::map<std::string, std::string> texts;
std::map<std::string, int> numbers;
bool serving = false;
sim::Pc computer;
int failing = 0;
void (*atStep)(size_t) = nullptr;
constexpr uint32_t GAP = 300;   // pause before each step, so pages can settle

const sim::Step* active() {   // the step under way, once its pause is over
  return current < steps.size() && clockMs - stepStart >= GAP ? &steps[current] : nullptr;
}

void save(const std::string& name) {
  size_t size = 0;
  void* png = picture.createPng(&size, 0, 0, picture.width(), picture.height());
  FILE* f = fopen((folder + "/" + name + ".png").c_str(), "wb");
  if (f) {
    fwrite(png, 1, size, f);
    fclose(f);
  }
  picture.releasePngMemory();
}

void readInput() {
  static std::string line;
  pollfd in = {0, POLLIN, 0};
  while (poll(&in, 1, 0) > 0) {
    char c;
    if (read(0, &c, 1) != 1) throw sim::ScriptEnded();
    if (c != '\n') {
      line += c;
      continue;
    }
    int x = 0, y = 0, x2 = 0, y2 = 0;
    char name[40];
    if (sscanf(line.c_str(), "!tap %d %d", &x, &y) == 2) steps.push_back({sim::Step::Tap, x, y, 0, ""});
    else if (sscanf(line.c_str(), "!drag %d %d %d %d", &x, &y, &x2, &y2) == 4) steps.push_back({sim::Step::Drag, x, y, 500, "", x2, y2});
    else if (sscanf(line.c_str(), "!skip %d", &x) == 1) steps.push_back({sim::Step::Skip, 0, 0, x * 1000, ""});
    else if (sscanf(line.c_str(), "!computer %d", &x) == 1) steps.push_back({sim::Step::Computer, x, 0, 0, ""});
    else if (sscanf(line.c_str(), "!shot %39s", name) == 1) steps.push_back({sim::Step::Shot, 0, 0, 0, name});
    else if (sscanf(line.c_str(), "!wifi %d %n", &x, &y) == 1) steps.push_back({sim::Step::Wifi, x, 0, 0, "HTTP/1.1 200 OK\r\nDate: Tue, 11 May 2027 13:20:00 GMT\r\n\r\n" + line.substr(y)});
    else arriving.push_back(line);
    line.clear();
  }
}

}  // namespace

namespace sim {

void serve() { serving = true; }


void start(const Body& b, const std::vector<Step>& s, const std::string& f) {
  body = b;
  steps = s;
  folder = f;
  journal.clear();
  told.clear();
  bluest = 0;
  loudestNow = 0;
  arriving.clear();
  linkNow = {};
  computer = {};
  failing = 0;
  wifiOn = false;
  wifiGives = board::Lookup::NoNetwork;
  atStep = nullptr;
  current = 0;
  clockMs = stepStart = 0;
  if (!picture.getBuffer()) {
    picture.setColorDepth(16);
    picture.createSprite(240, 320);
  }
}

int count(const std::string& text) {
  int n = 0;
  for (size_t at = journal.find(text); at != std::string::npos; at = journal.find(text, at + 1)) n++;
  return n;
}

bool logged(const std::string& text) { return journal.find(text) != std::string::npos; }

std::string since(const std::string& text) {
  size_t at = journal.find(text);
  return at == std::string::npos ? "" : journal.substr(at);
}

std::vector<std::string> moods() {
  std::vector<std::string> found;
  const std::string key = "mood: ";
  for (size_t at = journal.find(key); at != std::string::npos; at = journal.find(key, at + 1))
    found.push_back(journal.substr(at + key.size(), journal.find('\n', at) - at - key.size()));
  return found;
}

const Pc& pc() { return computer; }
void failSends(int n) { failing = n; }
void onStep(void (*f)(size_t)) { atStep = f; }
std::string lastTold() { return told.empty() ? "" : told.back(); }
int backlight() { return backlightNow; }
int ledLight() { return ledNow; }
int mostBlue() { return bluest; }
float loudest() { return loudestNow; }
bool everTold(const std::string& message) { return std::find(told.begin(), told.end(), message) != told.end(); }
bool everToldAbout(const std::string& text) {
  return std::any_of(told.begin(), told.end(), [&](const std::string& t) { return t.find(text) != std::string::npos; });
}
std::string savedText(const std::string& key) { return texts.count(key) ? texts[key] : ""; }
int saved(const std::string& key, int fallback) { return numbers.count(key) ? numbers[key] : fallback; }

}  // namespace sim

namespace board {

void begin() {}
uint32_t now() { return clockMs; }
uint32_t micros() { return clockMs * 1000; }

void wait(uint32_t ms) {
  if (serving) {
    readInput();
    if (current >= steps.size()) {
      usleep(ms * 1000);
      clockMs += ms;
      stepStart = clockMs;
      return;
    }
  }
  if (current >= steps.size()) throw sim::ScriptEnded();
  const sim::Step& s = steps[current];
  clockMs += s.kind == sim::Step::Skip && active() ? 500 : ms;   // skipping makes hours pass quickly
  uint32_t length = s.kind == sim::Step::Tap || (s.kind == sim::Step::Boot && !s.ms) ? 80 : s.ms;
  if (clockMs - stepStart < GAP + length) return;
  if (s.kind == sim::Step::Shot) save(s.name);
  if (s.kind == sim::Step::Light) lightReading = s.x;
  if (s.kind == sim::Step::Command) arriving.push_back(s.name);
  if (s.kind == sim::Step::Pairing) linkNow.passkey = s.x;
  if (s.kind == sim::Step::Computer) linkNow.computer = s.x;
  if (s.kind == sim::Step::Caps) linkNow.capsLock = s.x;
  if (s.kind == sim::Step::Card) body.sdCard = s.x;
  if (s.kind == sim::Step::Wifi) wifiGives = (Lookup)s.x, wifiAnswer = s.name;
  current++;
  stepStart = clockMs;
  if (atStep) atStep(current);
}

void log(const char* format, ...) {
  char line[300];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  printf("  %s\n", line);
  journal += std::string(line) + "\n";
}

lgfx::LGFXBase& screen() { return picture; }
void backlight(uint8_t v) { backlightNow = v; }
void panelColours(bool invert, bool rgb) { log("panel colours: invert %d, rgb %d", invert, rgb); }
bool touchFound() { return body.touchChip; }

bool touch(Point& p) {
  const sim::Step* s = active();
  if (!body.touchChip || !s) return false;
  if (s->kind == sim::Step::Tap || s->kind == sim::Step::Hold || (s->kind == sim::Step::Boot && s->x)) {
    p = {s->x, s->y};
    return true;
  }
  if (s->kind == sim::Step::Stroke) {   // back and forth across the glass
    p = {s->x + (int)(60 * sin(clockMs / 200.0)), s->y + (int)(14 * sin(clockMs / 90.0))};
    return true;
  }
  if (s->kind == sim::Step::Rub) {      // the same, but fast
    p = {s->x + (int)(60 * sin(clockMs / 45.0)), s->y + (int)(14 * sin(clockMs / 90.0))};
    return true;
  }
  if (s->kind == sim::Step::Carry) {    // rests for a second, then moves, then waits
    int moving = (int)(clockMs - stepStart - GAP) - 1000, part = moving < 0 ? 0 : moving * 1500 / s->ms;
    if (part > 1000) part = 1000;
    p = {s->x + (s->x2 - s->x) * part / 1000, s->y + (s->y2 - s->y) * part / 1000};
    return true;
  }
  if (s->kind == sim::Step::Circle) {   // once a second, 80 pixels from the middle
    double turn = (clockMs - stepStart - GAP) / 1000.0 * 6.2832;
    p = {s->x + (int)(80 * cos(turn)), s->y + (int)(80 * sin(turn))};
    return true;
  }
  if (s->kind == sim::Step::Drag) {
    int part = (clockMs - stepStart - GAP) * 1000 / s->ms;
    p = {s->x + (s->x2 - s->x) * part / 1000, s->y + (s->y2 - s->y) * part / 1000};
    return true;
  }
  return false;
}

bool bootPressed() {
  const sim::Step* s = active();
  return s && s->kind == sim::Step::Boot && clockMs - stepStart - GAP >= (uint32_t)s->ms / 2;   // halfway, if a finger is down too
}

void led(uint8_t r, uint8_t g, uint8_t b) {
  ledNow = r + g + b;
  if (b > bluest) bluest = b;
}
void play(const Note* notes, int count, int volume) {
  static Synth synth;
  synth.start(notes, count);
  float gain = gainOf(volume);
  while (synth.busy()) loudestNow = std::max(loudestNow, fabsf(synth.next() * gain));
}
bool ledLit() { return ledNow > 0; }
int lightSensor() { return lightReading >= 0 ? lightReading : 900 + (int)(700 * sin(clockMs / 400.0)); }

int64_t localTime() { return clockSetAt < 0 ? -1 : clockBase + (clockMs - clockSetAt) / 1000; }

void setLocalTime(int64_t seconds) {
  clockSetAt = clockMs;
  clockBase = seconds;
}

void beginLink(const std::string&) {}
void setName(const std::string& name) { log("bluetooth name: %s", name.c_str()); }

namespace {
bool sendable() {
  if (!linkNow.computer) return false;
  if (failing > 0) return failing--, false;
  return true;
}
}  // namespace

bool mouse(int8_t dx, int8_t dy, int8_t wheel, bool left, bool right) {
  if (!sendable()) return false;
  computer.x += dx, computer.y += dy, computer.wheel += wheel;
  if (dx || dy) computer.moves++;
  if (serving && (dx || dy)) printf("!mouse %d %d\n", dx, dy), fflush(stdout);   // for the browser's own cursor
  if (left != computer.left) log("pc: left button %s", left ? "down" : "up");
  if (right != computer.right) log("pc: right button %s", right ? "down" : "up");
  computer.left = left, computer.right = right;
  return true;
}
bool keyboard(uint8_t modifiers, uint8_t code) {
  if (!sendable()) return false;
  int key = modifiers << 8 | code;
  if (key != computer.key && key) log("pc: key %03X", key);
  computer.key = key;
  return true;
}
bool mediaKey(uint16_t code) {
  if (!sendable()) return false;
  if (code != computer.media && code) log("pc: media %02X", code);
  computer.media = code;
  return true;
}
void quickLink(bool quick) { log("pc: link %s", quick ? "quick" : "easy"); }
void dropComputer() {
  computer = {};
  computer.lost = true;
  linkNow.computer = false;
}
Link link() { return linkNow; }
void aimAtSender(bool) {}   // there is only ever one here; tests of Peers cover the rest
std::string linkReport() { return linkNow.computer ? "paired+keys" : "nobody"; }

bool receive(std::string& message, bool& fromComputer) {   // with an @ in front, it is from somewhere else
  if (arriving.empty()) return false;
  message = arriving.front();
  fromComputer = linkNow.computer && message[0] != '@';
  if (message[0] == '@') message.erase(0, 1);
  arriving.erase(arriving.begin());
  return true;
}

void send(const std::string& message) {
  told.push_back(message);
  if (!serving) return;
  printf(">%s\n", message.c_str());
  fflush(stdout);
}

std::string loadText(const char* key) { return texts.count(key) ? texts[key] : ""; }
void saveText(const char* key, const std::string& text) { texts[key] = text; }

void startFresh() {
  texts.clear();
  numbers.clear();
  log("cleared, restarting");
  if (!serving) throw sim::ScriptEnded();
  fflush(stdout);
  execl("/proc/self/exe", "program", "serve", "new", nullptr);
}

int loadNumber(const char* key, int fallback) { return sim::saved(key, fallback); }
void saveNumber(const char* key, int value) { numbers[key] = value; }

bool cardReady() { return body.sdCard && !body.card.empty(); }
bool retryCard() { return cardReady(); }

bool readFile(const char* path, std::vector<uint8_t>& data) {
  if (wifiOn) log("the card was used while Wi-Fi was on");
  if (!cardReady()) return false;
  std::ifstream f(body.card + path, std::ios::binary);
  if (!f) return false;
  data.assign(std::istreambuf_iterator<char>(f), {});
  return data.size() <= 65536;
}

bool writeFile(const char* path, const std::vector<uint8_t>& data) {
  if (wifiOn) log("the card was used while Wi-Fi was on");
  std::string full = body.card + path;
  std::filesystem::create_directories(std::filesystem::path(full).parent_path());
  std::ofstream f(full, std::ios::binary);
  f.write((const char*)data.data(), data.size());
  return (bool)f;
}

uint32_t freeMemory() { return 200 << 10; }
void lookUp(const std::string& network, const std::string& password, const std::string& host, const std::string& path) {
  log("wifi on: %s, %s password, %s%s", network.c_str(), password.empty() ? "no" : password == "correct horse" ? "the right" : "a wrong", host.c_str(), path.c_str());
  wifiOn = true;
  wifiSince = clockMs;
}
Lookup lookedUp(std::string& answer, int64_t& utc) {
  if (!wifiOn) return Lookup::None;
  if (clockMs - wifiSince < 4000) return Lookup::Busy;
  wifiOn = false;
  if (wifiGives == Lookup::Fine) return readAnswer(wifiAnswer, answer, utc) ? Lookup::Fine : Lookup::NoAnswer;
  return wifiGives;
}

uint32_t leastStack() { return 4096; }

SdReport checkSd() {
  if (!body.sdCard) return {};
  return {true, true, 15193, 1450};
}

}  // namespace board
