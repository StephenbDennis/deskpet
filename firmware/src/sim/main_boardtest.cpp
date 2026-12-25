// Plays the board test on a PC, checks what it recorded and saves each screen.
#include <stdio.h>
#include <sys/stat.h>

#include "../board.h"
#include "../boardtest/boardtest.h"
#include "sim.h"

using sim::Step;

namespace {

int failures = 0;

Step tap(int x, int y) { return {Step::Tap, x, y, 0, ""}; }
Step petting(int x, int y, int ms) { return {Step::Pet, x, y, ms, ""}; }
Step pause(int ms) { return {Step::Wait, 0, 0, ms, ""}; }
Step shot(const char* name) { return {Step::Shot, 0, 0, 0, name}; }
const Step LEFT = tap(60, 286), RIGHT = tap(180, 286), BOOT_PRESS = {Step::Boot, 0, 0, 0, ""};

void expect(bool ok, const char* what) {
  if (!ok) failures++;
  printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
}

void run(const char* title, const sim::Body& body, const std::vector<Step>& steps, const std::string& folder) {
  printf("\n%s\n", title);
  for (Result& r : results) r.state = State::Untested, r.note[0] = 0;
  mkdir(folder.c_str(), 0755);
  sim::start(body, steps, folder);
  try {
    runChecks();
    for (;;) {
      if (showSummary()) meetPet();
      else runChecks();
    }
  } catch (sim::ScriptEnded&) {
  }
}

// Whether every name and note fits side by side on the Results page.
bool resultsFit() {
  board::screen().setFont(&fonts::DejaVu12);
  for (Result& r : results)
    if (34 + board::screen().textWidth(r.name) + 8 + board::screen().textWidth(r.note) > 228) return false;
  return true;
}

bool is(Check c, State s, const char* note = nullptr) {
  return results[c].state == s && (!note || std::string(note) == results[c].note);
}

}  // namespace

int main() {
  mkdir("preview", 0755);

  run("Everything works", {}, {
      shot("01-touch"), tap(30, 72), tap(210, 68), tap(214, 290), tap(26, 294),
      petting(120, 170, 1500), shot("02-draw"), LEFT,
      shot("03-colours"), LEFT,
      shot("04-led-red"), LEFT, LEFT, shot("05-led-blue"), LEFT,
      shot("06-brightness"), LEFT,
      pause(3000), shot("07-light"), LEFT,
      shot("08-sd"), LEFT,
      shot("09-boot"), BOOT_PRESS,
      shot("10-results"), LEFT,
      pause(500), shot("11-pet"),
      petting(120, 180, 700), shot("12-pet-happy"),
      petting(120, 180, 5000), shot("13-pet-loving"), pause(5000),
      tap(100, 190), tap(100, 190), tap(100, 190), tap(100, 190), tap(100, 190), shot("14-pet-grumpy"),
      pause(7000), shot("15-pet-calm"), BOOT_PRESS, pause(100),
  }, "preview/working");
  for (int c = 0; c < CHECKS; c++) expect(results[c].state == State::Ok, results[c].name);
  expect(is(COLOURS, State::Ok, "as expected"), "colours keep the maker's settings");
  expect(resultsFit(), "results fit on the page");
  expect(sim::logged("pet mood 1"), "a little petting makes the pet happy");
  expect(sim::logged("pet mood 2"), "a lot of petting makes the pet loving");
  expect(sim::logged("pet mood 3"), "five pokes make the pet grumpy");

  run("Things go wrong", {true, false}, {
      tap(30, 72), tap(210, 68), tap(214, 290), tap(26, 294), RIGHT,
      RIGHT, RIGHT, LEFT,                 // colours match on the third setting
      LEFT, RIGHT,                        // the LED is wrong at green
      RIGHT, RIGHT,
      shot("01-no-card"), LEFT, RIGHT,    // try again once, then skip
      tap(120, 286), shot("02-results"),
  }, "preview/faults");
  expect(is(TOUCH, State::Problem, "line is off"), "touch problem recorded");
  expect(is(COLOURS, State::Ok, "RGB"), "colour settings are tried in turn");
  expect(is(LED, State::Problem, "wrong at GREEN"), "LED problem recorded");
  expect(is(BRIGHTNESS, State::Problem), "brightness problem recorded");
  expect(is(LIGHT, State::Problem), "light sensor problem recorded");
  expect(is(SD_CARD, State::Skipped, "no card"), "missing card is skipped");
  expect(is(BOOT, State::Problem), "BOOT problem recorded");
  expect(resultsFit(), "problem notes fit on the page");

  run("No touch chip", {false, true}, {
      shot("01-no-touch"), BOOT_PRESS, BOOT_PRESS, BOOT_PRESS, BOOT_PRESS, BOOT_PRESS, BOOT_PRESS, BOOT_PRESS,
      shot("02-results"), BOOT_PRESS, shot("03-pet"),
  }, "preview/no-touch");
  expect(is(TOUCH, State::Problem, "chip not found"), "missing touch chip recorded");
  expect(is(COLOURS, State::Skipped) && is(LED, State::Skipped), "BOOT skips checks");
  expect(is(BOOT, State::Ok) && is(SPEED, State::Ok), "BOOT works without touch");
  expect(sim::logged("pet appears") && !sim::logged("pet leaves"), "BOOT alone reaches the pet, who stays");

  run("Three misses on a target", {}, {tap(120, 150), tap(120, 150), tap(120, 150), pause(100)}, "preview/misses");
  expect(is(TOUCH, State::Problem, "92 px off"), "shifted touch recorded");

  printf("\n%s\n", failures ? "SOME CHECKS FAILED" : "all checks passed");
  return failures != 0;
}
