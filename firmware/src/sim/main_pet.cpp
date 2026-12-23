// Checks the pet's behaviour on a PC and saves pictures to preview/pet.
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <thread>

#include "../board.h"
#include "../deskpet_art.h"
#include "../name.h"
#include "../peers.h"
#include "../pet/animation.h"
#include "../pet/ballgame.h"
#include "../pet/countdown.h"
#include "../pet/glow.h"
#include "../pet/growth.h"
#include "../pet/pet.h"
#include "../pet/playtime.h"
#include "../pet/reminders.h"
#include "../pet/scene.h"
#include "../pet/signs.h"
#include "../pet/sounds.h"
#include "../pet/tasks.h"
#include "../pet/trackpad.h"
#include "sim.h"

using sim::Step;
using Moods = std::vector<std::string>;

namespace {

const std::string OUT = "preview/pet";
int failures = 0;

Step tap(int x, int y) { return {Step::Tap, x, y, 0, ""}; }
Step stroke(int ms) { return {Step::Stroke, 120, 190, ms, ""}; }
Step pause(int ms) { return {Step::Wait, 0, 0, ms, ""}; }
Step hold(int ms) { return {Step::Hold, 100, 190, ms, ""}; }
Step cardIn(bool there) { return {Step::Card, there, 0, 0, ""}; }
Step skip(double minutes) { return {Step::Skip, 0, 0, (int)(minutes * 60000), ""}; }
Step shot(const char* name) { return {Step::Shot, 0, 0, 0, name}; }
Step light(int reading) { return {Step::Light, reading, 0, 0, ""}; }
Step pairing(int code) { return {Step::Pairing, code, 0, 0, ""}; }
Step computer(bool there) { return {Step::Computer, there, 0, 0, ""}; }
Step caps(bool on) { return {Step::Caps, on, 0, 0, ""}; }
Step drag(int x, int y, int x2, int y2, int ms) { return {Step::Drag, x, y, ms, "", x2, y2}; }
Step command(const std::string& text) { return {Step::Command, 0, 0, 0, text}; }
const Step POKE = tap(100, 190), BOOT_PRESS = {Step::Boot, 0, 0, 0, ""}, OPEN_SETTINGS = {Step::Drag, 120, 8, 300, "", 120, 168};
const Step GO_RIGHT = {Step::Drag, 236, 150, 250, "", 100, 150}, GO_LEFT = {Step::Drag, 4, 150, 250, "", 140, 150};

void expect(bool ok, const char* what) {
  if (!ok) failures++;
  printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
}

void live(const std::vector<Step>& steps, const std::string& card = "") {
  sim::start({true, true, card}, steps, OUT);
  try {
    runPet();
  } catch (sim::ScriptEnded&) {
  }
}

// Runs part of a scenario with a pet of its own, as nothing carries over from the one before.
void apart(std::function<void()> part) {
  fflush(stdout);
  pid_t child = fork();
  if (child == 0) {
    failures = 0;
    part();
    fflush(stdout);
    _exit(failures);
  }
  int status = 0;
  waitpid(child, &status, 0);
  if (WIFEXITED(status)) failures += WEXITSTATUS(status);
  else expect(false, "crashed");
}

// Whether every mood was one that being left alone may bring.
bool onlyGentle(const Moods& moods) {
  for (const std::string& m : moods)
    if (m != "content" && m != "daydreaming" && m != "wistful" && m != "sleepy" && m != "asleep") return false;
  return true;
}

bool felt(const char* mood) {
  for (const std::string& m : sim::moods())
    if (m == mood) return true;
  return false;
}

// ---------------------------------------------------------------- scenarios

void daytime() {
  live({light(0), pause(600), shot("01-content"), stroke(1500), shot("02-happy"), skip(2.2), POKE, pause(3500), POKE, pause(200),
        POKE, POKE, POKE, POKE, shot("03-grumpy"), pause(4000), shot("04-back-turned"), stroke(4000), pause(200)});
  expect(sim::moods() == Moods({"content", "happy", "content", "grumpy", "happy"}), "stroking pleases, five pokes annoy, stroking makes up");
}

void grumpinessPasses() {
  live({light(0), POKE, POKE, POKE, POKE, POKE, skip(5.5)});
  expect(sim::moods() == Moods({"content", "grumpy", "content"}), "a grump passes by itself within 10 minutes");
}

void slowPokes() {
  std::vector<Step> steps = {light(0)};
  for (int i = 0; i < 12; i++) steps.insert(steps.end(), {POKE, pause(1000)});
  live(steps);
  expect(sim::moods() == Moods({"content"}), "slow pokes never annoy");
}

void ignoredForADay() {
  live({light(0), command("time 12:00"), skip(7.2 * 60), shot("05-evening"), skip(178), shot("06-sleepy"), skip(32),
        shot("07-asleep"), skip(9.5 * 60)});
  expect(onlyGentle(sim::moods()), "a whole day of being ignored brings no bad mood");
  expect(felt("daydreaming") && felt("wistful") && felt("sleepy") && felt("asleep"), "the pet passes the time instead");
  expect(sim::moods().back() == "content", "and ends it content");
}

void night() {
  live({light(700), command("time 23:30"), skip(12), pause(200)});
  expect(sim::moods().back() == "asleep" && sim::backlight() == 0, "the screen goes dark after 10 minutes of sleep");
}

void nightPeek() {
  live({light(700), command("time 23:30"), skip(12), POKE, pause(1500), shot("08-night-clock")});
  expect(sim::backlight() > 0 && sim::moods().back() == "asleep", "a touch at night shows the clock and doesn't wake the pet");
  expect(sim::backlight() < 40, "and it stays dim");
}

void wokenUp() {
  live({light(700), command("time 23:30"), pause(3000), POKE, POKE, POKE, POKE, POKE, skip(2)});
  expect(sim::moods() == Moods({"content", "asleep", "grumpy", "asleep"}), "woken up, the pet grumbles for a minute and goes back to sleep");
}

void tuckedIn() {
  live({light(200), command("time 22:05"), pause(500), stroke(900), pause(200), stroke(5000), skip(9 * 60)});
  expect(sim::moods() == Moods({"content", "sleepy", "asleep", "content"}), "a long stroke tucks a sleepy pet in until morning");
}

void darkRoomWithoutClock() {
  live({light(800), skip(4), light(0), pause(5000), light(800), skip(4)});
  expect(sim::moods() == Moods({"content"}), "without a clock, a few dark minutes mean nothing");
}

void nightWithoutClock() {
  live({light(800), skip(11), light(0), skip(2)});
  expect(sim::moods() == Moods({"content", "sleepy", "asleep", "content"}), "without a clock, a dark room is night and light is morning");
}

void settingsPage() {
  live({light(0), command("time 14:20"), OPEN_SETTINGS, shot("09-settings"), tap(140, 62), tap(140, 62), tap(140, 99), tap(220, 136), tap(180, 210),
        tap(180, 247), shot("10-settings-changed"), tap(120, 297), pause(2000)});
  expect(sim::saved("brightness", 100) == 80, "brightness is saved");
  expect(sim::saved("volume", 40) == 30 && sim::count("sound: chirp") == 1, "so is the volume, with a chirp to hear it by");
  expect(sim::saved("led", 1) == 0 && sim::ledLight() == 0, "the LED can be switched off");
  expect(sim::saved("saver", 0) == 1, "battery saver is saved");
  expect(board::localTime() % 86400 / 60 == 15 * 60 + 20, "the clock can be set by hand");
  expect(sim::moods() == Moods({"content"}), "opening the settings is not a poke or a stroke");
}

void ledSwitch() {   // seen while the page is still open
  live({light(0), command("time 14:20"), OPEN_SETTINGS, tap(180, 210), pause(200)});
  expect(sim::ledLight() == 0 && !sim::logged("settings closed"), "the LED goes out the moment it is switched off");
}

void ledSwitchBack() {
  live({light(0), command("time 14:20"), OPEN_SETTINGS, tap(180, 210), tap(180, 210), pause(200)});
  expect(sim::ledLight() > 0 && !sim::logged("settings closed"), "and comes back the moment it is switched on");
}

void ledStaysOff() {
  live({light(0), command("time 14:20"), OPEN_SETTINGS, tap(180, 210), tap(120, 297), pause(1000), stroke(2000), command("mood excited"), pause(3000), skip(5)});
  expect(sim::ledLight() == 0 && sim::saved("led", 1) == 0, "and stays off in every mood");
}

void settingsClose() {
  live({light(0), OPEN_SETTINGS, pause(21000)});
  expect(sim::logged("settings closed"), "the settings close by themselves");
}

void batterySaver() {
  board::saveNumber("saver", 1);
  live({light(0), skip(3)});
  expect(sim::backlight() == 0, "battery saver rests the screen after 2 minutes");
}

void batterySaverWakes() {
  board::saveNumber("saver", 1);
  live({light(0), skip(3), POKE, POKE, POKE, POKE, pause(500)});
  expect(sim::backlight() > 0 && sim::moods() == Moods({"content"}), "a touch wakes the screen");
}

void quietButton() {
  live({light(0), BOOT_PRESS, skip(58)});
  expect(sim::ledLight() == 0, "BOOT keeps the LED off");
}

void quietEnds() {
  live({light(0), BOOT_PRESS, skip(61.5), pause(2500)});
  expect(sim::ledLight() > 0, "and it comes back after an hour");
}

// 14:20 on Tuesday 22 December 2026, in local seconds since 1970
constexpr int64_t TUESDAY = 1797949200, HOURS = 3600, DAYS = 86400;
const Step LATER = tap(60, 295), DONE = tap(180, 295);

Step clockAt(int64_t t) { return command("{\"hello\":1,\"time\":" + std::to_string(t) + "}"); }
Step remind(int64_t at, const char* text, int repeat = 0, bool important = false) {
  return command("{\"add\":{\"at\":" + std::to_string(at) + ",\"repeat\":" + std::to_string(repeat) +
                 ",\"important\":" + (important ? "true" : "false") + ",\"text\":\"" + text + "\"}}");
}
bool told(const char* text) { return sim::lastTold().find(text) != std::string::npos; }

void reminderDone() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 120, "Call Mom about the weekend"), skip(1.5), shot("11-before-reminder"), skip(1.8),
        shot("12-reminder"), DONE, pause(600), shot("13-reminder-done")});
  expect(sim::logged("reminder: Call Mom") && sim::logged("reminder done"), "a reminder appears and can be ticked off");
  expect(told("\"reminders\":[]") && told("\"due\":0"), "the web page hears that it is done");
  expect(sim::moods().back() == "happy", "finishing something cheers the pet up");
}

void reminderWaitsAMinute() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 30, "Tea"), skip(1), pause(200)});
  expect(!sim::logged("reminder: Tea") && sim::mostBlue() > 40, "in the first minute only the LED changes");
}

void noReminder() {
  live({light(0), clockAt(TUESDAY), skip(1), pause(200)});
  expect(sim::ledLight() > 0 && sim::mostBlue() < 10, "without a reminder the LED only shows the mood");
}

void reminderTouch() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 30, "Tea"), skip(1), POKE, pause(300)});
  expect(sim::logged("reminder: Tea"), "a touch in that minute shows it straight away");
}

void reminderIgnored() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 30, "Tea"), skip(6 * 60)});
  expect(onlyGentle(sim::moods()), "ignoring a reminder for hours upsets nobody");
  expect(sim::saved("saver", 0) == 0 && told("\"text\":\"Tea\""), "and it is still there");
}

void reminderLater() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 10, "Tea"), skip(1.5), LATER, skip(5), POKE, pause(200)});
  expect(sim::logged("again in 10 minutes") && told("\"due\":0"), "Later puts it away");
}

void reminderLaterReturns() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 10, "Tea"), skip(1.5), LATER, skip(11.5)});
  expect(!told("\"due\":0"), "and it comes back after 10 minutes");
}

void reminderLong() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 10, "Pick up the parcel from the neighbours before they go to bed"), skip(1.5),
        shot("14-long-reminder")});
  expect(sim::logged("Pick up the parcel"), "a long reminder is shown");
}

void quietHoursHold() {
  live({light(700), clockAt(TUESDAY + 9 * HOURS), remind(TUESDAY + 9 * HOURS + 60, "Laundry"), skip(120)});
  expect(!sim::logged("reminder: Laundry"), "an ordinary reminder waits through quiet hours");
}

void quietHoursEnd() {
  live({light(0), clockAt(TUESDAY + 9 * HOURS), remind(TUESDAY + 9 * HOURS + 60, "Laundry"), skip(8 * 60)});
  expect(sim::logged("reminder: Laundry"), "and appears in the morning");
}

void quietHoursImportant() {
  live({light(700), clockAt(TUESDAY + 9 * HOURS), remind(TUESDAY + 9 * HOURS + 1200, "Medicine", 0, true), skip(23), shot("15-night-reminder")});
  expect(sim::logged("reminder: Medicine"), "an important one appears at night");
  expect(sim::backlight() >= 20 && sim::backlight() < 45, "dimly, but readable");
}

void reminderSurvivesRestart() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + DAYS, "Bins \\\"out\\\"", 2)});
  live({light(0), clockAt(TUESDAY)});
  expect(told("Bins \\\"out\\\"") && told("\"repeat\":2"), "reminders survive a restart");
}

void noDate() {
  live({light(0), command("time 14:20"), remind(TUESDAY, "Tea"), skip(5)});
  expect(!sim::logged("reminder: Tea"), "nothing goes off while the date is unknown");
}

void reminderList() {
  Reminders r;
  for (int i = 0; i < 25; i++) r.add({0, TUESDAY + 1000 - i, Repeat::Once, false, "x"});
  expect(r.all().size() == 20 && r.all()[0].at < r.all()[19].at, "the list holds 20, in order");
  Reminders w;
  int64_t friday = TUESDAY + 3 * DAYS;
  w.add({0, friday, Repeat::Weekdays, false, "Stand-up"});
  w.track(friday, false);
  w.done(friday + 100);
  expect(w.all()[0].at == friday + 3 * DAYS, "a weekday reminder skips the weekend");
  Reminders d;
  d.add({0, TUESDAY, Repeat::Daily, false, "Water the plant"});
  d.track(TUESDAY + 5 * DAYS + 60, false);
  d.done(TUESDAY + 5 * DAYS + 60);
  expect(d.all()[0].at == TUESDAY + 6 * DAYS, "missed days don't pile up");
  Reminders x;
  x.load("[[1,2,3");
  x.load("{}");
  x.load("[[null,9,\"a\",5],7]");
  expect(x.all().size() <= 2, "damaged storage doesn't crash the pet");
}

void webPage() {
  live({light(0), clockAt(TUESDAY), command("{\"set\":{\"brightness\":300,\"led\":false,\"quietFrom\":1380,\"quietTo\":-5}}"), pause(500)});
  expect(told("\"brightness\":100") && told("\"led\":false") && told("\"quietFrom\":1380") && told("\"quietTo\":0"),
         "settings from the page are kept within limits");
  expect(sim::ledLight() == 0 && sim::saved("quietFrom", 0) == 1380, "used and saved");
}

void webPageNonsense() {
  for (const char* text : {"{", "{\"add\":5}", "{\"add\":{\"text\":\"\"}}", "{\"set\":[1]}", "{\"remove\":\"x\"}", "{\"time\":\"now\"}", "[]", "", "?"})
    live({light(0), command(text), pause(200)});
  live({light(0), command("{\"add\":{\"text\":\"\"}}")});
  expect(told("error"), "nonsense from the page gets a polite refusal");
}

void pairingCode() {
  live({light(0), pairing(4711), shot("16-pairing"), pairing(0), computer(true), pause(500), shot("17-after-pairing")});
  expect(sim::logged("computer connected") && told("\"computer\":true"), "pairing shows a code, then the pet returns");
}

void otherQuietHours() {
  live({light(0), clockAt(TUESDAY), command("{\"set\":{\"quietFrom\":900,\"quietTo\":960}}"), skip(150)});
  expect(sim::moods() == Moods({"content", "sleepy", "asleep", "content"}), "quiet hours can be moved");
}

std::string contents(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

void store(const std::string& path, const std::string& data) { std::ofstream(path, std::ios::binary) << data; }

void card() {
  const std::string folder = OUT + "/card", happy = folder + "/emotions/happy/body.pet", grumpy = folder + "/emotions/grumpy/body.pet";
  std::filesystem::remove_all(folder);
  live({pause(100)}, folder);
  expect(sim::logged("animations: from the card") && !sim::logged("trouble"), "animations are put on the card and played from it");
  std::string original = contents(happy);

  std::string mine = original;   // version 0 marks a file as the owner's
  mine[4] = mine[5] = 0;
  mine[10] ^= 0x55;
  store(happy, mine);
  store(grumpy, "not an animation");
  live({pause(100), command("mood grumpy"), pause(300)}, folder);
  expect(contents(happy) == mine, "a file of your own is never changed");
  expect(sim::logged("grumpy/body.pet is not usable"), "a broken file is noticed");
  expect(sim::logged("using the built-in pictures"), "and the pet uses the built-in copy");

  constexpr int COLOURS = sizeof(deskpet_palette) / sizeof(deskpet_palette[0]);
  installSheet(sheet_happy, deskpet_palette, COLOURS, 2);
  installSheet(sheet_sleepy, deskpet_palette, COLOURS, 2);
  expect(contents(happy) == mine, "not even by an update");
  expect(contents(folder + "/emotions/sleepy/body.pet")[4] == 2, "an update replaces the pet's own old files");
}

void cardTrouble() {
  const std::string folder = OUT + "/card2";
  std::filesystem::remove_all(folder);
  live({light(0), cardIn(false), pause(300), command("mood happy"), skip(1.5), shot("30-unwell"), POKE, pause(400), shot("31-explanation"),
        tap(180, 295), pause(300), cardIn(true), POKE, pause(400), tap(180, 295), pause(300)},
       folder);
  expect(felt("unwell") && sim::logged("medicine didn't help"), "without the card pet feels unwell and says why");
  expect(sim::logged("medicine helped") && sim::moods().back() == "content", "pushing it back in and giving medicine helps");
}

void cardDismissed() {
  const std::string folder = OUT + "/card2";
  live({light(0), cardIn(false), pause(300), command("mood happy"), skip(1.5), POKE, pause(400), tap(60, 295), skip(3 * 60)}, folder);
  expect(sim::moods().back() != "unwell", "Not now is respected");
}

void neverHadACard() {
  live({light(0), skip(5)});
  expect(sim::moods() == Moods({"content"}), "a pet that never had a card isn't ill");
}

void everyMood() {   // each drawn at a few moments
  std::vector<Step> steps = {light(0), command("time 14:20")};
  for (int i = 0; i < MOODS; i++) {
    std::string name = moodName((Mood)i);
    steps.insert(steps.end(), {command("mood " + name), pause(i == (int)Mood::Daydreaming || i == (int)Mood::Wistful ? 6500 : 1200),
                               {Step::Shot, 0, 0, 0, "mood-" + name}});
  }
  steps.insert(steps.end(), {command("mood content"), pause(8000), command("mood excited"), pause(3500), {Step::Shot, 0, 0, 0, "mood-excited-glass"},
                             command("mood startled"), pause(9000), {Step::Shot, 0, 0, 0, "mood-startled-peek"}});
  live(steps);
  int seen = 0;
  for (int i = 0; i < MOODS; i++) seen += felt(moodName((Mood)i));
  expect(seen == MOODS, "all 17 emotions can be shown");
}

void longPetting() {
  live({light(0), stroke(12000), pause(200)});
  expect(sim::moods() == Moods({"content", "happy", "loving"}), "a long petting session makes the pet loving");
}

void surprised() {
  live({light(0), POKE, POKE, POKE, POKE, POKE, pause(4000), POKE, pause(500), hold(1600), pause(300)});
  expect(sim::moods() == Moods({"content", "grumpy", "startled", "content"}), "a tap from behind startles, a still finger coaxes back");
}

void surprisedAlone() {
  live({light(0), POKE, POKE, POKE, POKE, POKE, pause(4000), POKE, skip(1)});
  expect(sim::moods() == Moods({"content", "grumpy", "startled", "content"}), "and the pet comes back alone too");
}

void welcomeBack() {
  live({light(0), computer(true), pause(7000), computer(false), skip(5), computer(true), skip(3)});
  expect(sim::moods() == Moods({"content", "excited", "content"}), "the pet is excited when the computer comes back, but not after a short drop");
}

void welcomeAtNight() {
  live({light(700), command("time 23:30"), pause(1000), computer(true), skip(3)});
  expect(sim::moods() == Moods({"content", "asleep"}), "but never at night");
}

// ---------------------------------------------------------------- rooms

Step task(const char* text) { return command(std::string("{\"task\":{\"text\":\"") + text + "\"}}"); }
Step flick(int x, int y, int x2, int y2, int ms = 150) { return {Step::Drag, x, y, ms, "", x2, y2}; }
const Step NOTES = tap(200, 40), CLIPBOARD = tap(30, 280), HOURGLASS = tap(200, 210), JAR = tap(30, 185), LAMP = tap(212, 175);

void rooms() {
  live({light(0), command("time 14:20"), GO_RIGHT, pause(500), shot("40-walking-in"), pause(2500), shot("41-desk"), GO_RIGHT, pause(2500),
        shot("42-playroom"), GO_RIGHT, GO_RIGHT, GO_LEFT, GO_LEFT, GO_LEFT, GO_LEFT, pause(2500), shot("43-bedroom-day"), GO_LEFT, skip(3.5), shot("44-home-again")});
  expect(sim::logged("room 2") && sim::logged("room 3") && sim::logged("room 0"), "swiping from the side changes rooms");
  expect(sim::count("room 4") == 1 && !sim::logged("room 5") && !sim::logged("room -1"), "and stops at the ends");
  expect(told("\"mood\":\"content\""), "the pet goes home by itself");
  expect(!felt("happy") && !felt("grumpy"), "and changing rooms is not a stroke or a poke");
}

void roomsAtNight() {
  live({light(700), command("time 23:30"), pause(5000), shot("45-asleep"), GO_RIGHT, pause(800), shot("46-empty-living"), GO_RIGHT, pause(500),
        HOURGLASS, tap(60, 84), pause(400), skip(2)});
  expect(sim::moods() == Moods({"content", "asleep"}), "visiting other rooms at night doesn't wake the pet");
  expect(sim::logged("timer set for 1 minutes") && sim::logged("timer finished"), "and a timer still works");
}

void taskList() {
  live({light(0), clockAt(TUESDAY), task("Reply to Sam"), task("Book the dentist for the whole family"), task("Bins"), pause(300), shot("47-notes"),
        NOTES, pause(300), tap(100, 65), tap(100, 110), shot("48-tasks"), tap(100, 155), tap(120, 297), pause(1500), shot("49-proud")});
  expect(sim::logged("tasks opened") && sim::saved("treats", 0) == 3, "each finished task earns a treat");
  expect(sim::moods().back() == "proud", "finishing them all makes the pet proud");
}

void taskUndone() {
  live({light(0), task("One"), task("Two"), NOTES, pause(300), tap(100, 65), tap(100, 65), tap(100, 65), tap(100, 65), tap(120, 297)});
  expect(sim::saved("treats", 9) == 0, "ticking and unticking earns nothing");
}

void taskLimits() {
  live({task("1"), task("2"), task("3"), task("4"), task("5"), pause(300), shot("50-five-notes"), task("6"), pause(100)});
  expect(told("holds 5 tasks") && sim::savedText("tasks").find("\"6\"") == std::string::npos, "the wall holds five");
  Tasks t;
  t.add("a");
  t.add("b \"quoted\" \\ caf\xc3\xa9");
  t.setDone(1, true);
  Tasks u;
  u.load(t.save());
  expect(u.all().size() == 2 && u.all()[0].done && u.all()[1].text == "b \"quoted\" \\ caf??", "tasks survive a restart");
  u.load("[[1,2,3");
  u.load("{\"a\":1}");
  u.load("[7,[null],[1]]");
  expect(u.all().size() <= 3, "damaged storage doesn't crash the pet");
}

void taskNextDay() {
  live({light(0), clockAt(TUESDAY), task("Done today"), task("Still open"), skip(6), NOTES, pause(300), tap(100, 65), tap(120, 297), skip(12 * 60)});
  expect(sim::savedText("tasks").find("Done today") == std::string::npos, "finished tasks are gone the next day");
  expect(sim::savedText("tasks").find("Still open") != std::string::npos && onlyGentle(Moods({sim::moods().back()})), "open ones stay, without fuss");
}

void timerRuns() {
  live({light(0), GO_RIGHT, pause(1500), HOURGLASS, pause(300), shot("51-timer-choices"), tap(180, 84), pause(1500), shot("52-timer-running"),
        HOURGLASS, pause(500), shot("53-timer-page"), tap(120, 297), GO_LEFT, pause(3000), skip(2), shot("54-hourglass-held"), skip(3.2),
        shot("55-timer-done"), DONE, pause(300)});
  expect(sim::logged("timer set for 5 minutes") && sim::logged("timer finished"), "a timer runs its 5 minutes");
  expect(sim::logged("timer done") && told("\"due\":0"), "and can be ticked off");
}

void timerEnds() {
  live({light(0), GO_RIGHT, pause(1500), HOURGLASS, tap(60, 84), pause(500), skip(1.1), shot("56-times-up"), LATER, skip(1), pause(200)});
  expect(sim::logged("timer set for 1 minutes") && sim::logged("timer finished") && sim::logged("goes on for 5 minutes"), "it rings, and can go on for 5 more");
  Countdown c;
  c.start(1000, 60000);
  expect(c.sand(1000) == 0 && c.sand(30000) == 1 && c.sand(60900) == 2 && c.sand(61000) == 3 && c.rang(61000) && !c.rang(60999), "the sand runs down with the time");
}

void timerIgnored() {
  live({light(0), GO_RIGHT, pause(1500), HOURGLASS, tap(60, 84), skip(40)});
  expect(onlyGentle(sim::moods()) && told("\"due\":0"), "an ignored timer gives up after half an hour");
}

void catching() {
  live({light(0), command("room 3"), pause(2000), flick(160, 200, 110, 120), pause(300), shot("57-ball-in-the-air"), pause(700), shot("58-caught"),
        pause(1200), flick(60, 220, 120, 100), pause(2500), pause(200)});
  expect(sim::logged("caught, 1 in a row"), "the pet catches a flicked ball");
  expect(!felt("grumpy"), "and flicking is not poking");
  int caught = 0, missed = 0;
  for (int i = 0; i < 400; i++) {   // throws of every kind
    BallGame g;
    g.flick(5 + i % 40, 10 + i % 30, (i * 37) % 180 - 90, -((i * 53) % 90));
    bool got = false;
    for (int t = 0; t < 500 && (g.playing() || t == 0); t++) {
      g.step(0.02f);
      got |= g.justCaught();
      if (g.ballX() < 0 || g.ballX() > 48 || g.ballY() < 0 || g.ballY() > 58) missed = -1000;
    }
    if (g.playing()) missed = -1000;   // it must always come to rest
    (got ? caught : missed)++;
  }
  printf("  of 400 throws the pet caught %d and missed %d\n", caught, missed);
  expect(missed >= 25 && caught >= 300, "most throws are caught, some aren't, and the ball never gets lost");
}

void treat() {
  live({light(0), task("One"), NOTES, tap(100, 65), tap(120, 297), command("room 3"), pause(2000), JAR, pause(600), shot("59-treat"), pause(3000), JAR,
        pause(500)});
  expect(sim::logged("treat, 0 left") && sim::saved("treats", 9) == 0, "a treat goes from the jar to pet, and an empty jar gives none");
}

void lamp() {
  live({light(0), command("time 21:40"), command("room 0"), pause(2500), shot("60-lamp-lit"), LAMP, pause(500), shot("61-lamp-out"), LAMP,
        pause(300), {Step::Hold, 212, 175, 1000, ""}, pause(500), shot("62-night-light"), tap(120, 160), pause(500)});
  expect(sim::logged("night light opened") && sim::logged("night light closed"), "holding the lamp gives a white screen until the next touch");
}

void lightsOut() {
  live({light(0), command("time 22:05"), pause(500), stroke(2500), pause(300), shot("63-tucked-in"), pause(4500), shot("64-lights-out")});
  expect(sim::moods().back() == "asleep", "tucked in, the pet puts out the lamp");
}

void sunriseAlarm() {
  live({light(800), command("time 06:20"), command("{\"set\":{\"alarm\":400}}"), skip(8), pause(100)});
  expect(sim::backlight() < 20, "before the sunrise the screen is dark");
  live({light(800), command("time 06:20"), command("{\"set\":{\"alarm\":400}}"), skip(18), shot("65-sunrise"), pause(100)});
  expect(sim::backlight() > 120 && sim::ledLight() > 60, "it brightens before the alarm");
  live({light(800), command("time 06:20"), command("{\"set\":{\"alarm\":400}}"), skip(20.2), pause(4000), shot("66-good-morning")});
  expect(sim::logged("good morning") && sim::moods().back() == "happy", "then the pet gets up");
  live({light(800), command("time 06:20"), command("{\"set\":{\"alarm\":400}}"), skip(18), POKE, skip(12), pause(200)});
  expect(sim::backlight() < 20 && !sim::logged("good morning"), "a touch ends it");
}

void peekabooGame() {
  live({light(0), skip(1), light(800), pause(1200), light(0), pause(1000), shot("67-peekaboo")});
  expect(sim::logged("peekaboo") && sim::moods().back() == "happy", "covering the light sensor plays peekaboo");
}

void peekabooCovered() {
  live({light(0), skip(1), light(800), pause(1200), pause(100)});
  expect(sim::backlight() == 0, "the screen goes black while it is covered");
}

void roomLightOff() {
  live({light(0), skip(1), light(800), pause(6000)});
  int after = sim::backlight();
  live({light(0), skip(1), light(800), pause(9000)});
  expect(!sim::logged("peekaboo") && after > 0 && sim::backlight() > 0, "switching the room light off doesn't leave it black");
}

// ---------------------------------------------------------------- growth and nature

const Step YES = DONE, NO = LATER;
Step rub(int ms) { return {Step::Rub, 100, 190, ms, ""}; }
void grown(int bond, int shown) {   // starts the next life with a history
  board::saveText("growth", "1 " + std::to_string(bond) + " 9 " + std::to_string(shown) + " 0 0 0 0 0");
}

void growing() {
  Growth g;
  expect(g.unlocked() == 0 && g.daysToNext() == 2, "a new pet learns something within two days, untouched");
  int days = 0, last = 0;
  bool steady = true;
  while (g.unlocked() < GIFTS && days < 1000) {
    g.newDay();
    days++;
    steady &= g.unlocked() - last <= 1 && g.unlocked() >= last;
    last = g.unlocked();
  }
  expect(days == 55 && g.daysToNext() == 0 && steady, "one thing at a time, and everything in 55 days of being ignored");
  Growth k;
  int busy = 0;
  while (k.unlocked() < GIFTS) {
    k.newDay();
    busy++;
    for (int i = 0; i < 50; i++) k.kindness(2);
  }
  expect(busy == 28, "or 28 with attention, however much there is");
  Growth again;
  again.load(k.save());
  expect(again.save() == k.save() && again.unlocked() == GIFTS, "it survives a restart");
  for (const char* junk : {"", "1", "1 2 3", "9 9 9 9 9 9 9 9 9", "1 -5 -5 -5 -5 -5 -5 -5 -5", "1 999999999 0 99 99 999 999 999 77"}) {
    Growth j;
    j.load(junk);
    if (j.bond() < 0 || j.shown() > j.unlocked() || (int)j.nature() > 3) expect(false, "damaged storage is made safe");
  }
}

void natures() {
  Growth g;
  auto spend = [&](Nature n, int days) {
    for (int i = 0; i < days; i++) {
      for (int j = 0; j < 100; j++) g.treated(n, 3);
      g.newDay();
    }
  };
  spend(Nature::Cuddly, 1);
  expect(g.nature() == Nature::Easygoing, "one day doesn't change the pet's nature");
  spend(Nature::Cuddly, 3);
  expect(g.nature() == Nature::Cuddly, "a few days of petting make the pet cuddly");
  spend(Nature::Cheeky, 5);
  expect(g.nature() == Nature::Cheeky, "and play then makes the pet cheeky");
  spend(Nature::Easygoing, 14);
  expect(g.nature() == Nature::Easygoing, "left alone, the pet is easygoing again within two weeks, never shy");
}

void ignoredAndGrowing() {
  live({light(0), clockAt(TUESDAY), skip(3 * 24 * 60)});
  int bond = 0, days = 0;
  sscanf(sim::savedText("growth").c_str(), "1 %d %d", &bond, &days);
  expect(days == 4 && bond == 40, "days together count without a touch");
  expect(onlyGentle(sim::moods()) && !sim::logged("new:") && !sim::logged("trick"), "and the pet doesn't call for attention over it");
}

void newTrick() {
  grown(20, 0);
  live({light(0), clockAt(TUESDAY), skip(30), stroke(1500), pause(1900), shot("70-new-trick"), pause(3000), shot("71-proud-of-it")});
  expect(sim::logged("new: twirl") && sim::moods().back() == "proud", "after a touch, the pet proudly shows a new trick");
  expect(sim::count("new:") == 1, "just the one");
}

void newOutfit() {
  grown(95, 2);
  live({light(0), clockAt(TUESDAY), stroke(1500), pause(2500), shot("72-found-something"), POKE, pause(400), shot("73-shall-i-wear-it"), YES,
        pause(9000), shot("74-scarf")});
  expect(sim::moods() == Moods({"content", "happy", "curious", "happy"}), "a new outfit makes the pet curious");
  expect(sim::logged("question about the scarf") && sim::saved("outfit", 0) == 1, "a tap brings one question, and yes puts it on");
}

void questionIgnored() {
  grown(95, 2);
  live({light(0), stroke(1500), pause(2500), POKE, pause(500), skip(2), pause(500)});
  expect(sim::logged("question about the scarf") && sim::moods().back() == "content" && told("\"due\":0"), "an ignored question disappears");
  expect(sim::saved("outfit", 0) == 0 && told("\"scarf\""), "the scarf waits on the web page");
}

void neverAsked() {
  grown(95, 2);
  live({light(0), stroke(1500), skip(8), POKE, pause(500)});
  expect(sim::moods() == Moods({"content", "happy", "curious", "content"}) && !sim::logged("question"), "and curiosity passes if nobody asks");
}

void saidNo() {
  grown(95, 2);
  live({light(0), stroke(1500), pause(2500), POKE, pause(500), NO, pause(500)});
  expect(sim::saved("outfit", 0) == 0 && sim::moods().back() == "content", "no is fine too");
}

const Step TOYS = tap(210, 240);
void newToy() {
  grown(55, 1);
  live({light(0), stroke(1500), pause(2500), POKE, pause(400), YES, pause(2500), shot("75-star-ball"), TOYS, pause(200), TOYS, pause(200)});
  expect(sim::logged("question about the star ball") && sim::logged("toy 1"), "a new toy starts a game");
  expect(sim::logged("toy 0") && sim::saved("toy", 9) == 1, "a tap on the toys swaps them");
}

void planeGame() {
  grown(220, 5);
  live({light(0), command("room 3"), pause(1500), TOYS, TOYS, pause(300), flick(80, 200, 160, 120), pause(500), shot("76-plane"), pause(6000)});
  expect(sim::saved("toy", 0) == 2, "the paper plane comes after the star ball");
}

void toysFly() {
  for (Toy toy : {Toy::StarBall, Toy::Plane}) {
    int caught = 0;
    bool lost = false;
    for (int i = 0; i < 400; i++) {
      BallGame g;
      g.setToy(toy);
      g.flick(5 + i % 40, 10 + i % 30, (i * 37) % 180 - 90, -((i * 53) % 90));
      bool got = false;
      for (int t = 0; t < 750 && (g.playing() || t == 0); t++) {
        g.step(0.02f);
        got |= g.justCaught();
        lost |= g.ballX() < 0 || g.ballX() > 48 || g.ballY() < 0 || g.ballY() > 58;
      }
      lost |= g.playing();
      caught += got;
    }
    printf("  toy %d: caught %d of 400\n", (int)toy, caught);
    expect(!lost && caught >= 300 && caught <= 380, "this toy can be caught and missed, and never gets lost");
  }
}

void everyTrick() {
  grown(600, 9);
  live({light(0), command("time 14:20"), command("trick 1"), pause(100), shot("77-wave"), pause(1500), command("trick 2"), shot("78-twirl"), pause(1500),
        command("trick 3"), pause(100), shot("79-somersault"), pause(1500), command("trick 4"), pause(500), shot("80-juggling"), pause(3000),
        command("trick 5"), shot("81-smoke"), pause(500), shot("82-vanished"), pause(2000), command("{\"wear\":2}"), command("trick 3"), pause(100),
        shot("83-hat-somersault"), pause(1500), shot("84-hat"), command("{\"wear\":3}"), command("room 2"), pause(2500), shot("85-crown-desk"),
        command("trick 9")});
  expect(sim::moods() == Moods({"content"}) && sim::saved("outfit", 0) == 3, "every trick can be shown, in any outfit");
}

void outfitsEverywhere() {   // worn in every mood that keeps it on
  grown(600, 9);
  std::vector<Step> steps = {light(0), command("time 14:20"), command("{\"wear\":2}")};
  for (const char* m : {"happy", "playful", "proud", "loving", "grumpy", "sleepy", "curious", "startled"})
    steps.insert(steps.end(), {command(std::string("mood ") + m), pause(std::string(m) == "startled" ? 0 : 1200), {Step::Shot, 0, 0, 0, std::string("hat-") + m}});
  steps.insert(steps.end(), {command("mood excited"), pause(6000), shot("hat-excited"), command("{\"wear\":1}"), command("mood curious"), pause(500),
                             shot("scarf-curious"), command("mood grumpy"), pause(500), shot("scarf-grumpy")});
  live(steps);
  expect(sim::saved("outfit", 0) == 1, "outfits can be changed from the web page");
}

void notYours() {
  live({command("{\"wear\":3}"), pause(200)});
  expect(sim::saved("outfit", 0) == 0, "the pet can't wear what hasn't been unlocked");
}

void highFive() {
  live({light(0), stroke(1500), POKE, pause(400), shot("86-high-five"), pause(200)});
  expect(sim::count("trick") == 1 && !felt("grumpy"), "tapping a happy pet gets a high five");
  live({light(0), stroke(1500), POKE, POKE, POKE, POKE, POKE, POKE, pause(200)});
  expect(sim::moods().back() == "grumpy", "but five quick pokes still annoy");
}

void tickling() {
  live({light(0), rub(5000), shot("87-giggles"), pause(300)});
  expect(sim::moods() == Moods({"content", "happy"}), "fast rubbing tickles");
  live({light(0), rub(14000), pause(200)});
  expect(sim::moods().back() == "grumpy", "and is annoying after 10 seconds");
}

void shortPat() {
  live({light(0), {Step::Drag, 60, 190, 400, "", 220, 190}, pause(200)});
  expect(felt("happy"), "a short pat counts");
}

void cuddly() {
  board::saveText("growth", "1 0 9 0 0 60 0 0 1");
  live({light(0), command("time 14:20"), stroke(4500), pause(200), command("mood content"), pause(16900), shot("88-cuddly"), pause(400), shot("88-cuddly-b"), pause(400), shot("88-cuddly-c")});
  expect(felt("loving"), "a cuddly pet melts sooner");
}

void notYetCuddly() {
  live({light(0), stroke(4500), pause(200)});
  expect(!felt("loving") && felt("happy"), "than an easygoing one");
}

void cheeky() {
  board::saveText("growth", "1 0 9 0 0 0 60 0 2");
  live({light(0), command("time 14:20"), POKE, POKE, POKE, POKE, POKE, POKE, pause(22000), shot("89-cheeky")});
  expect(!felt("grumpy"), "a cheeky pet takes more teasing");
}

void shy() {
  board::saveText("growth", "1 0 9 0 0 0 0 60 3");
  live({light(0), command("time 14:20"), pause(23800), shot("90-shy")});
  expect(sim::moods() == Moods({"content"}), "a shy pet is still content");
}

void roughHandling() {
  live({light(0), POKE, POKE, POKE, POKE, POKE, pause(4000), POKE, pause(300)});
  int a, b, c, d, cuddly, cheeky, shy;
  sscanf(sim::savedText("growth").c_str(), "1 %d %d %d %d %d %d %d", &a, &b, &c, &d, &cuddly, &cheeky, &shy);
  expect(shy == 8 && cuddly == 0, "rough handling makes the pet a little shyer");
}

void startsNothing() {
  live({light(0), command("time 08:00"), skip(12 * 60)});
  expect(!sim::logged("unasked") && !sim::logged("invitation"), "at first, the pet starts nothing");
}

void startsSome() {
  live({light(0), command("time 08:00"), command("{\"set\":{\"forward\":1}}"), skip(38 * 60)});
  int n = sim::count("a trick unasked");
  expect(n >= 2 && n <= 4 && !sim::logged("invitation"), "on Some, a wave or trick twice a day at most");
  expect(!felt("playful"), "and no invitations");
}

void startsPlay() {
  live({light(0), command("time 08:00"), command("{\"set\":{\"forward\":2}}"), skip(10 * 60)});
  int n = sim::count("an invitation");
  expect(n >= 5 && n <= 10 && sim::count("unasked") <= 2, "on Playful, one invitation an hour at most");
}

void acceptsInvitation() {
  live({light(0), command("mood playful"), pause(500), POKE, pause(500)});
  expect(told("\"mood\":\"playful\"") && sim::moods() == Moods({"content", "playful"}), "a tap accepts it");
}

void surpriseAtNight() {
  grown(20, 0);
  live({light(700), command("time 23:30"), pause(2000), stroke(1500), pause(4000)});
  expect(!sim::logged("new:"), "nothing new is shown at night");
}

// ---------------------------------------------------------------- lifting, circling, reminders on the pet

Step carryTo(int x, int y, int ms = 2500) { return {Step::Carry, 100, 190, ms, "", x, y}; }
Step circles(int ms, int x = 120, int y = 184) { return {Step::Circle, x, y, ms, ""}; }
const Step CLOCK = tap(120, 298);

void pickedUp() {
  live({light(0), command("time 14:20"), carryTo(180, 60), shot("91-landing"), pause(1500), shot("92-landed")});
  expect(sim::logged("picked up") && sim::logged("landed") && sim::moods() == Moods({"content", "happy"}), "the pet can be picked up and put down");
  expect(!sim::logged("trick") && !sim::logged("settings") && !sim::logged("room"), "without anything else happening");
}

void pickedUpEverywhere() {
  live({light(0), command("room 2"), pause(2500), carryTo(60, 60), pause(2500), shot("93-desk-after"), command("room 3"), pause(2500), carryTo(150, 80),
        pause(3000), shot("94-playroom-after"), command("room 0"), pause(2500), carryTo(100, 40), pause(2500)});
  expect(sim::count("picked up") == 3 && sim::count("landed") == 3, "in every room");
}

void notPickedUp() {
  live({light(700), command("time 23:30"), pause(3000), carryTo(180, 60), pause(1000)});
  expect(!sim::logged("picked up") && sim::moods() == Moods({"content", "asleep"}), "a sleeping pet is left in bed");
}

void grumpyNotPickedUp() {
  live({light(0), POKE, POKE, POKE, POKE, POKE, pause(200), carryTo(100, 190), pause(500)});
  expect(!sim::logged("picked up"), "and a grumpy one won't be picked up");
}

void interruptedCarry() {   // a timer rings while the pet hangs from a finger
  live({light(0), command("room 2"), pause(1500), HOURGLASS, tap(60, 84), command("room 1"), skip(0.75), carryTo(150, 60, 14000), pause(1500), DONE, pause(1000),
        POKE, pause(200)});
  expect(sim::logged("picked up") && sim::logged("timer finished") && sim::logged("landed") && sim::logged("timer done"), "a card puts pet down safely");
}

void dizzy() {
  live({light(0), command("time 14:20"), circles(3200), pause(300), shot("95-dizzy"), pause(4000)});
  expect(sim::count("dizzy") == 1 && !felt("grumpy"), "circling a finger around pet makes the pet dizzy");
}

void notDizzy() {
  live({light(0), stroke(9000), rub(3000), circles(1800), pause(500)});
  expect(!sim::logged("dizzy"), "petting, tickling and a turn or two don't");
}

void dizzyAsleep() {
  live({light(700), command("time 23:30"), pause(3000), circles(6000), pause(500)});
  expect(!sim::logged("dizzy") && sim::moods() == Moods({"content", "asleep"}), "nor does it happen asleep");
}

void firstTimes() {
  int64_t noon = TUESDAY / DAYS * DAYS + 12 * 3600;
  expect(firstTime(12 * 60 + 5, Repeat::Once, noon) == noon + 300, "a time still to come is today");
  expect(firstTime(11 * 60, Repeat::Once, noon) == noon + 23 * 3600 && firstTime(12 * 60, Repeat::Daily, noon) == noon + DAYS, "a time gone by is tomorrow");
  int64_t friday = noon + 3 * DAYS;
  expect(firstTime(11 * 60, Repeat::Weekdays, friday) == friday + 3 * DAYS - 3600, "and weekdays skip the weekend");
}

const Step NEW = tap(180, 295), SET = tap(180, 295), HOUR_UP = tap(196, 153), MINUTE_UP = tap(196, 197), REPEAT = tap(120, 240);
void setOnPet() {
  live({light(0), clockAt(TUESDAY), CLOCK, pause(200), shot("96-no-reminders"), NEW, pause(200), shot("97-what"), tap(60, 70), pause(200), shot("98-when"),
        HOUR_UP, MINUTE_UP, REPEAT, pause(200), shot("99-when-changed"), SET, pause(300), shot("99b-planned"), tap(60, 295), pause(300)});
  expect(sim::logged("reminders opened") && sim::logged("reminder set on the pet"), "tapping the clock sets a reminder on pet");
  Reminders r;
  r.load(sim::savedText("reminders"));
  int64_t now = board::localTime();
  bool right = r.all().size() == 1 && r.all()[0].text == "Drink water" && r.all()[0].repeat == Repeat::Daily;
  int64_t in = right ? r.all()[0].at - now : 0;
  expect(right && in > 70 * 60 && in < 85 * 60 && r.all()[0].at % 300 == 0, "with the words, time and repeat that were picked");
  expect(told("Drink water"), "and the web page hears about it");
}

void ringsOnPet() {
  live({light(0), clockAt(TUESDAY), CLOCK, NEW, tap(180, 70), SET, tap(60, 295), skip(17), pause(300), DONE, pause(300)});
  expect(sim::logged("reminder: Stretch") && sim::logged("reminder done"), "and it comes up when it is due");
}

void removedOnPet() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 7200, "Call the dentist about moving the appointment to Thursday"), remind(TUESDAY + 100000, "Bins", 2), CLOCK,
        pause(200), shot("99c-list"), tap(80, 66), pause(200), shot("99d-one"), tap(60, 295), pause(200), tap(80, 66), tap(180, 295), tap(60, 295), pause(300)});
  Reminders r;
  r.load(sim::savedText("reminders"));
  expect(r.all().size() == 1 && r.all()[0].text == "Bins", "one can be looked at, and removed");
}

void changedMind() {
  live({light(0), clockAt(TUESDAY), CLOCK, NEW, tap(120, 297), NEW, tap(60, 126), tap(60, 295), tap(60, 295), pause(300), CLOCK, NEW, tap(60, 70), skip(1),
        pause(300)});
  expect(sim::savedText("reminders").find("Drink") == std::string::npos && sim::count("reminders closed") == 2, "backing out or walking away adds nothing");
}

void manyReminders() {
  std::vector<Step> steps = {light(0), clockAt(TUESDAY)};
  for (int i = 0; i < 20; i++) steps.push_back(remind(TUESDAY + 9000 + i * 60, "Fill the list"));
  steps.insert(steps.end(), {CLOCK, pause(200), shot("99e-full"), tap(180, 295), pause(300), POKE});
  live(steps);
  expect(sim::logged("reminders closed"), "a full list only offers to close");
}

void clockWithoutDate() {
  live({light(0), command("time 14:20"), CLOCK, pause(200), shot("99f-no-date"), tap(180, 295), pause(300)});
  expect(sim::count("reminders opened") == 1 && sim::logged("reminders closed"), "without a date, the pet says how to set it");
}

void clockOnDesk() {
  live({light(0), command("time 14:20"), command("room 2"), pause(1500), HOURGLASS, tap(180, 84), pause(500), tap(120, 293), pause(300), tap(120, 297), pause(300)});
  expect(sim::count("timer opened") == 2 && !sim::logged("reminders opened"), "while the desk shows the timer, a tap there opens the timer");
}

// ---------------------------------------------------------------- sound

void saveSound(const std::string& name, const std::vector<float>& samples) {
  std::filesystem::create_directories("preview/sound");
  FILE* f = fopen(("preview/sound/" + name + ".wav").c_str(), "wb");
  auto number = [&](uint32_t v, int bytes) { fwrite(&v, 1, bytes, f); };
  uint32_t size = samples.size() * 2;
  fwrite("RIFF", 1, 4, f), number(36 + size, 4), fwrite("WAVEfmt ", 1, 8, f), number(16, 4), number(1, 2), number(1, 2);
  number(Synth::RATE, 4), number(Synth::RATE * 2, 4), number(2, 2), number(16, 2), fwrite("data", 1, 4, f), number(size, 4);
  for (float v : samples) number((uint16_t)(int16_t)(v * 32767), 2);
  fclose(f);
}

void everySound() {
  std::vector<float> all;
  bool within = true, audible = true, ends = true, finishes = true;
  for (int i = 0; i < pet::SOUNDS; i++) {
    int count;
    const Note* notes = pet::notesOf((pet::Sound)i, count);
    Synth synth;
    synth.start(notes, count);
    std::vector<float> one;
    while (synth.busy() && one.size() < Synth::RATE * 5) one.push_back(synth.next());
    float most = 0;
    for (float v : one) most = std::max(most, fabsf(v));
    within &= most < 1;
    audible &= most > 0.2f;
    ends &= fabsf(one.back()) < 0.01f && fabsf(one.front()) < 0.05f;
    finishes &= one.size() < Synth::RATE * 2.5;
    printf("  %-10s %4d ms, peak %.2f\n", pet::soundName((pet::Sound)i), (int)(one.size() * 1000 / Synth::RATE), most);
    saveSound(pet::soundName((pet::Sound)i), one);
    all.insert(all.end(), one.begin(), one.end());
    all.insert(all.end(), Synth::RATE * 6 / 10, 0.0f);
  }
  saveSound("all-sounds", all);
  expect(within && audible && finishes, "every sound can be heard, never overloads, and is short");
  expect(ends, "and starts and ends softly, without a click");
  Synth cut;   // one sound cutting off another
  int a, b;
  const Note *first = pet::notesOf(pet::Sound::Whee, a), *second = pet::notesOf(pet::Sound::Chirp, b);
  cut.start(first, a);
  float before = 0, jump = 0, usual = 0;
  for (int i = 0; i < 6000; i++) {
    if (i == 4000) cut.start(second, b);
    float v = cut.next();
    if (i > 3500 && i < 4000) usual = std::max(usual, fabsf(v - before));
    if (i >= 4000 && i < 4100) jump = std::max(jump, fabsf(v - before));
    before = v;
  }
  expect(jump <= usual * 1.2f, "one sound can cut off another without a click");
  expect(gainOf(0) == 0 && gainOf(40) < 0.2f && gainOf(100) <= 0.6f, "volume stays within what a small speaker can take");
}

// How much of the rounding noise is left where people can hear it, in decibels below the sound.
void quietSoundsAreSmooth() {
  const float PI2 = 6.28318531f, amplitude = gainOf(40) * Voice::FULL;
  const int REST = Voice::restFor(40);
  auto noise = [&](bool plain) {
    Stepper stepper;
    const int N = 22050 / 4, M = N * Stepper::STEPS;
    std::vector<float> error(M);
    uint8_t first[Stepper::STEPS];
    stepper.push(REST, first);
    float last = REST;
    for (int i = 0; i < N; i++) {
      float sample = REST + amplitude * sinf(PI2 * 1000 * i / 22050), next[Stepper::STEPS];
      uint8_t steps[Stepper::STEPS];
      stepper.push(sample, steps);
      for (int j = 0; j < Stepper::STEPS; j++) {
        next[j] = last + (sample - last) * (j + 1) / Stepper::STEPS;
        error[i * Stepper::STEPS + j] = (plain ? roundf(sample) : steps[j]) - (plain ? sample : next[j]);
      }
      last = sample;
    }
    double heard = 0;   // the part between 100 Hz and 8 kHz, one narrow band at a time
    for (int hz = 100; hz < 8000; hz += 20) {
      double re = 0, im = 0;
      for (int i = 0; i < M; i++) re += error[i] * cos(PI2 * hz * i / 88200.0), im += error[i] * sin(PI2 * hz * i / 88200.0);
      heard += 2 * (re * re + im * im) / ((double)M * M) * (20 / (88200.0 / M));
    }
    return 10 * log10(amplitude * amplitude / 2 / heard);
  };
  double before = noise(true), after = noise(false);
  printf("  noise under a quiet sound: %.0f dB below it, was %.0f dB\n", after, before);
  expect(after > 45 && after > before + 10, "quiet sounds are smooth");
  Stepper still;
  uint8_t steps[Stepper::STEPS];
  bool steady = true;
  for (int i = 0; i < 100; i++) still.push(30 + sinf(i) * 9, steps);
  still.push(30, steps);
  for (int i = 0; i < 100; i++) {
    still.push(30, steps);
    for (uint8_t step : steps) steady &= step == 30;
  }
  expect(steady, "and silence is perfectly still");
}

// The speaker's pin rests low, because its noise grows with how high it rests.
void restsLow() {
  bool roomy = true, ends = true, prompt = true, gentle = true;
  int slowest = 0, longest = 0, lastStep = 0;
  uint8_t steps[Stepper::STEPS];
  for (int volume : {10, 40, 60, 100}) {
    for (int i = 0; i < pet::SOUNDS; i++) {
      int count, before = 0, after = 0;
      const Note* notes = pet::notesOf((pet::Sound)i, count);
      Voice voice;
      voice.start(notes, count, volume);
      bool begun = false;
      int most = 0, least = 255;
      for (int t = 0; voice.busy() && t < Synth::RATE * 4; t++) {
        begun |= voice.ready();
        if (!begun) before++;
        voice.next(steps);
        if (begun && voice.ready())
          for (uint8_t v : steps) most = std::max<int>(most, v), least = std::min<int>(least, v);
        after = t;
      }
      roomy &= least > 0 && most < 255;
      slowest = std::max(slowest, before), longest = std::max(longest, after);
      lastStep = std::max<int>(lastStep, steps[Stepper::STEPS - 1]);
      ends &= !voice.busy();
      voice.next(steps);   // the board keeps going for a few blocks more, so the pin has settled before it is let go
      for (int t = 0; t < 64; t++) {
        voice.next(steps);
        for (uint8_t v : steps) ends &= v == 0;
      }
      prompt &= before < Synth::RATE * 0.05f && after < Synth::RATE * 2.5f;
    }
    Voice silent;   // rising and falling without a sound
    static const Note NOTHING = {Note::Rest, 0, 0, 50, 0, 0};
    silent.start(&NOTHING, 1, volume);
    float mean = 0;
    while (silent.busy()) {
      float sum = 0;
      for (int t = 0; t < 22; t++) {   // a millisecond at a time
        silent.next(steps);
        for (uint8_t v : steps) sum += v / 88.0f;
      }
      gentle &= fabsf(sum - mean) < 6;
      mean = sum;
    }
  }
  printf("  sounds begin within %d ms and are over within %d ms; last step %d\n", slowest * 1000 / Synth::RATE, longest * 1000 / Synth::RATE, lastStep);
  printf("  resting at %d of 255 at volume 40, %d at 60, %d at 100, was 127\n", Voice::restFor(40), Voice::restFor(60), Voice::restFor(100));
  expect(Voice::restFor(60) < 40 && Voice::restFor(100) < 70, "the speaker rests low");
  expect(roomy, "with room for every sound at every volume");
  expect(ends && prompt, "starting promptly and going back to ground after");
  expect(gentle, "without a pop");
  Voice voice;   // turning the volume up and down while sounds play
  int count;
  const Note* notes = pet::notesOf(pet::Sound::Chirp, count);
  bool clear = true;
  for (int i = 0; i < 20; i++) {
    voice.start(notes, count, i % 2 ? 100 : 10);
    for (int t = 0; t < 3000; t++) {
      voice.next(steps);
      if (i > 0) for (uint8_t v : steps) clear &= v > 0;
    }
  }
  expect(clear, "even while the volume changes");
}

void talks() {
  live({light(0), command("time 14:20"), POKE, pause(3500), stroke(1500), pause(500), rub(2500), pause(300), carryTo(150, 80), pause(2500)});
  expect(sim::logged("sound: boop") && sim::logged("sound: chirp") && sim::logged("sound: giggle") && sim::logged("sound: whee") && sim::logged("sound: land"),
         "the pet answers touches with sounds");
  expect(sim::loudest() > 0.05f && sim::loudest() < 0.2f, "softly, at the usual volume");
}

void grumbles() {
  live({light(0), POKE, POKE, POKE, POKE, POKE, pause(500)});
  expect(sim::count("sound: hmph") == 1, "the last straw brings a hmph");
}

void coos() {
  live({light(0), stroke(16000), pause(200)});
  expect(sim::count("sound: coo") >= 2 && sim::count("sound: coo") <= 5, "a long petting session brings a coo now and then");
}

void timesKept() {
  const uint32_t DAY_MS = 86400000;
  expect(isWithin(700, 1001, 1000) && isWithin(700, 1001, 1600) && !isWithin(700, 1001, 1800) && !isWithin(700, 0, 100), "a touch counts from the moment it happens");
  bool ever = false;
  for (int days = 1; days < 49; days++) ever |= isWithin(10000, 1001, 1000 + days * DAY_MS);
  expect(!ever, "and one from weeks ago never seems recent");
}

void neverUnasked() {
  grown(20, 0);
  live({light(0), clockAt(TUESDAY), command("{\"set\":{\"forward\":2}}"), computer(true), skip(24 * 60)});
  expect(sim::logged("a trick unasked") && sim::logged("invitation") && !sim::logged("sound:"), "left alone for a day, the pet never makes a sound");
}

void quietAtNight() {
  live({light(700), command("time 23:30"), pause(2000), POKE, POKE, POKE, POKE, POKE, pause(4000), POKE, stroke(3000), pause(500)});
  expect(felt("grumpy") && !sim::logged("sound:"), "in quiet hours there is no sound at all");
}

void quietWithoutClock() {
  live({light(800), skip(11), POKE, POKE, POKE, POKE, POKE, pause(500)});
  expect(felt("grumpy") && !sim::logged("sound: hmph"), "nor in a dark room when the time is unknown");
}

void volumeOff() {
  live({light(0), command("{\"set\":{\"volume\":0}}"), POKE, stroke(3000), command("sound chirp"), pause(500)});
  expect(!sim::logged("sound:") && sim::loudest() == 0 && sim::saved("volume", 40) == 0, "sound can be switched off");
}

void hushButton() {
  live({light(0), BOOT_PRESS, POKE, stroke(3000), pause(200)});
  expect(!sim::logged("sound:"), "BOOT keeps the pet silent for an hour");
}

void timerSound() {
  live({light(0), command("time 14:20"), command("room 2"), pause(1500), HOURGLASS, tap(60, 84), skip(1.1), skip(3), DONE});
  expect(sim::count("sound: timer") == 1, "a finished timer hoots once");
}

void knocks() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 60, "Take medicine", 0, true), skip(3.5), pause(100)});
  expect(sim::logged("reminder: ") && !sim::logged("sound:"), "an important reminder starts in silence");
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 60, "Take medicine", 0, true), skip(60)});
  expect(sim::count("sound: knock") == 3, "knocks after 3 minutes, and gives up after 3 knocks");
}

void noKnock() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 60, "Water the plant"), skip(60)});
  expect(sim::logged("reminder: ") && !sim::logged("sound:"), "other reminders never make a sound");
}

void noKnockAtNight() {
  live({light(700), clockAt(TUESDAY + 9 * HOURS + 1800), remind(TUESDAY + 9 * HOURS + 1860, "Take medicine", 0, true), skip(30)});
  expect(sim::logged("reminder: ") && !sim::logged("sound:"), "and none do in quiet hours");
}

// ---------------------------------------------------------------- focus sessions and signs

const Step FOCUS_TAB = tap(180, 18), FIRST_CHOICE = tap(60, 84), CLOSE_PAGE = tap(120, 297);
int clicks() { return sim::count("button down") + sim::count("pc: key") + sim::count("pc: media"); }

void focusRuns() {
  live({light(0), command("time 14:20"), computer(true), pause(9000), GO_RIGHT, pause(1500), HOURGLASS, FOCUS_TAB, pause(300), shot("b0-focus-page"), FIRST_CHOICE, pause(1500), shot("b1-focused"), skip(8),
        POKE, pause(400), shot("b2-time-left"), CLOSE_PAGE, pause(300), skip(7.2), pause(300), shot("b3-focus-done"), DONE, pause(2000), shot("b4-proud")});
  expect(sim::logged("focus for 15 minutes") && felt("focused") && sim::count("timer opened") == 2, "a focus session starts at the Desk, and a tap on pet shows the time left");
  expect(sim::logged("focus finished, 15 minutes") && felt("proud") && sim::saved("treats", 0) == 1, "finishing it makes the pet proud and earns a treat");
  expect(sim::logged("focus noted") && told("\"due\":0") && told("\"focus\":0"), "and the card can be put away");
  Moods m = sim::moods();
  size_t at = std::find(m.begin(), m.end(), "focused") - m.begin();
  expect(at + 1 < m.size() && m[at + 1] == "proud", "the pet concentrates the whole time");
}

void focusBreak() {
  live({light(0), command("time 14:20"), command("focus 15"), skip(15.2), tap(60, 295), pause(300), skip(5.2)});
  expect(sim::logged("a break of 5 minutes") && sim::logged("timer finished"), "it can lead into a 5-minute break");
}

void focusHoldsBack() {
  apart([] {
    live({light(0), clockAt(TUESDAY), command("{\"focus\":25}"), remind(TUESDAY + 120, "Water the plant"), skip(20), pause(200)});
    expect(felt("focused") && !sim::logged("reminder: "), "ordinary reminders wait until it is over");
  });
  apart([] {
    live({light(0), clockAt(TUESDAY), command("{\"focus\":25}"), remind(TUESDAY + 120, "Water the plant"), skip(25.5), DONE, skip(1.5), pause(200)});
    expect(sim::logged("reminder: Water the plant"), "and then they come");
  });
  apart([] {
    live({light(0), clockAt(TUESDAY), command("{\"focus\":25}"), remind(TUESDAY + 120, "Take medicine", 0, true), skip(5), pause(200)});
    expect(sim::logged("reminder: Take medicine"), "but important ones come through");
  });
}

void focusEndsEarly() {
  apart([] {
    live({light(0), command("time 14:20"), command("focus 25"), pause(3000), skip(5), hold(2000), pause(500)});
    expect(sim::logged("focus ended early") && sim::moods().back() == "content" && sim::saved("treats", 0) == 0 && !sim::logged("picked up"), "holding the pet ends it early, without fuss");
  });
  apart([] {
    live({light(0), command("time 14:20"), command("focus 25"), pause(3000), POKE, pause(300), tap(180, 210), pause(500)});
    expect(sim::logged("focus ended early") && onlyGentle(Moods({sim::moods().back()})), "and so does the button");
  });
}

void focusUndisturbed() {
  live({light(0), command("time 14:20"), command("focus 25"), pause(3000), stroke(3000), POKE, CLOSE_PAGE, POKE, CLOSE_PAGE, stroke(500), command("room 3"), pause(3000), drag(120, 200, 180, 60, 150), pause(3000), skip(4), pause(300)});
  expect(sim::moods() == Moods({"content", "focused"}), "petting and playing don't break the pet's concentration");
  expect(sim::logged("room 2"), "and the pet goes back to the Desk");
}

void focusAtNight() {
  apart([] {
    live({light(100), command("time 23:30"), pause(2000), command("focus 15"), skip(5), pause(300), shot("b5-focus-night")});
    expect(sim::moods().back() == "focused" && sim::backlight() > 0 && sim::backlight() < 60, "the pet stays up for one at night, dimly");
  });
  apart([] {
    live({light(100), command("time 23:30"), pause(2000), command("focus 15"), skip(20), DONE, skip(3), pause(300)});
    expect(felt("proud") && sim::moods().back() == "asleep" && !sim::logged("sound:"), "is still proud, silently, and then goes to bed");
  });
}

void focusIgnored() {
  live({light(0), command("time 14:20"), command("focus 15"), skip(50), pause(300)});
  expect(told("\"due\":0") && onlyGentle(Moods({sim::moods().back()})), "a finished session nobody saw gives up after half an hour");
}

void focusAndTimer() {
  live({light(0), command("time 14:20"), command("focus 25"), pause(2500), HOURGLASS, tap(60, 18), FIRST_CHOICE, skip(1.2), pause(300), DONE, pause(500)});
  expect(sim::logged("timer finished") && sim::moods().back() == "focused", "a timer can run and ring during a session");
}

void signTimes() {
  constexpr uint32_t M = 60000;
  auto run = [&](std::function<bool(int)> here, std::function<bool(int)> quiet, int minutes) {
    Signs s;
    std::vector<std::pair<int, Sign>> seen;
    for (int m = 0; m < minutes; m++) {
      Sign sign = s.follow(1000 + m * M, here(m), quiet(m), true);
      if (sign != Sign::None) seen.push_back({m, sign});
    }
    return seen;
  };
  auto always = [](int) { return true; };
  auto never = [](int) { return false; };
  auto day = run(always, never, 400);
  expect(day.size() == 2 && day[0].first == 180 && day[1].first == 360 && day[0].second == Sign::Break, "3 hours at the computer brings a break sign, and 3 more another");
  expect(run([](int m) { return m < 100 || m >= 106; }, never, 280).empty(), "a break of 5 minutes starts the count again");
  expect(run([](int m) { return m < 100 || m >= 102; }, never, 200).size() == 1, "but a short dropout doesn't");
  expect(run(never, always, 2000).empty(), "without a computer there is never a sign");
  auto night = run(always, [](int m) { return m >= 60 && m < 570; }, 740);
  expect(night.size() == 1 && night[0].first == 75 && night[0].second == Sign::Bedtime, "there is one bedtime sign a night, and a computer left on overnight brings no break sign in the morning");
}

void signsOff() {
  live({light(0), command("time 12:00"), command("{\"set\":{\"signs\":false}}"), computer(true), skip(13 * 60)});
  expect(!sim::logged("sign: ") && !felt("worried") && sim::saved("signs", 1) == 0, "switched off, the pet holds up no signs, and remembers that");
}

void signsAlone() {
  live({light(0), command("time 12:00"), skip(24 * 60)});
  expect(!sim::logged("sign: "), "without a computer there are none either");
}

void breakSign() {
  live({light(0), command("time 12:00"), computer(true), skip(180.4), pause(300), shot("b6-break-sign"), skip(1), pause(300)});
  expect(sim::count("sign: a break") == 1 && felt("worried") && sim::moods().back() != "worried" && !sim::logged("sound:"), "without any setting up, the pet silently holds one up for a minute");
}

void stretches() {
  apart([] {
    live({light(0), command("time 12:00"), computer(true), skip(180.4), pause(300), POKE, pause(2500), shot("b7-stretch-1"), pause(15000), shot("b7-stretch-2"), pause(15000), shot("b7-stretch-3"),
          pause(15000), shot("b7-stretch-4"), pause(15000)});
    expect(sim::logged("stretched") && sim::moods().back() == "happy" && told("\"due\":0"), "a tap starts a 1-minute stretch, and the pet is happy about it");
  });
  apart([] {
    live({light(0), command("time 12:00"), computer(true), skip(180.4), pause(300), POKE, pause(500), DONE, pause(300), tap(60, 295), pause(500)});
    expect(!sim::logged("stretched") && told("\"due\":0") && onlyGentle(Moods({sim::moods().back()})), "which can be stopped");
  });
}

void bedtimeSign() {
  static int petStoodAt = -99;
  sim::start({true, true, ""}, {light(100), command("time 22:20"), computer(true), skip(25.2), pause(9000), shot("b8-bedtime-sign"), POKE, pause(1500), skip(120)}, OUT);
  sim::onStep([](size_t step) { if (step == 6) petStoodAt = pet::petX(); });
  try { runPet(); } catch (sim::ScriptEnded&) {}
  printf("  the pet stands at %d with the sign\n", petStoodAt);
  expect(petStoodAt >= 0 && petStoodAt <= 20, "the pet comes out where it can be seen");
  expect(sim::count("sign: bedtime") == 1 && sim::logged("good night") && sim::moods().back() == "asleep" && !sim::logged("sound:"), "past bedtime it holds up a moon, once, and a tap sends it to bed");
}

// ---------------------------------------------------------------- play time

void playTimes() {
  int tugs = 0, moved = 0;
  uint32_t longest = 0, furthest = 0;
  bool returns = true, sometimesTurned = false, sometimesHidden = false;
  for (uint32_t seed = 1; seed < 60; seed++) {
    PlayTime p;
    uint32_t random = seed * 2654435761u, began = 0, now = 4294900000u;   // the clock wraps round on the way
    p.start(now);
    float x = 0, y = 0;
    bool was = false;
    for (; p.on(); now += 10) {
      random = random * 1664525 + 1013904223;
      p.step(now, true, random >> 2);
      sometimesTurned |= p.upsideDown();
      sometimesHidden |= p.hiding();
      if (p.tugging() && !was) tugs++, began = now, x = y = 0;
      if (!p.tugging() && was) {
        longest = std::max(longest, now - began);
        returns &= fabsf(x) < 12 && fabsf(y) < 12;
      }
      was = p.tugging();
      float dx, dy;
      p.pull(now, dx, dy);
      if (dx || dy) moved++;
      x += dx, y += dy;
      furthest = std::max(furthest, (uint32_t)hypotf(x, y));
    }
    returns &= now - 4294900000u <= PlayTime::LASTS + 10;
  }
  printf("  %.1f tugs in each play time, up to %.1f seconds and %u steps\n", tugs / 59.0, longest / 1000.0, (unsigned)furthest);
  expect(longest <= 3000 && longest > 1500 && moved, "no tug lasts more than 3 seconds");
  expect(returns && furthest < 300, "each puts the cursor back about where it was, and play ends after 10 minutes");
  expect(sometimesTurned && sometimesHidden, "the pet hides, or turns the screen upside down");
  PlayTime p;
  p.start(0);
  for (uint32_t t = 0; t < 300000; t += 10) p.step(t, false, t);
  expect(!p.tugging() && !p.loose(), "and nothing is tugged while something else is going on");
}

const Step PLAY_TAB = tap(220, 18), START_PLAY = tap(120, 228), ON_PET = tap(70, 200);
std::vector<Step> playing(std::vector<Step> then) {
  std::vector<Step> steps = {light(0), command("time 14:20"), computer(true), pause(9000), command("room 4"), pause(2500), tap(200, 200), PLAY_TAB, pause(300), START_PLAY, pause(300)};
  steps.insert(steps.end(), then.begin(), then.end());
  return steps;
}

void playTugs() {
  live(playing({pause(1000), shot("c0-play-time"), pause(2800), shot("c1-tug-1"), pause(300), shot("c1-tug-2"), pause(300), shot("c1-tug-3"), pause(606000)}));   // at full speed, unlike a skip
  expect(felt("mischievous") && sim::count("tug") >= 10 && sim::pc().moves > 2000, "in play time, the pet tugs the cursor");
  expect(clicks() == 0 && !sim::logged("pc: left") && !sim::pc().wheel, "and never clicks, scrolls or types");
  printf("  the cursor ends up %d, %d steps away\n", sim::pc().x, sim::pc().y);
  expect(abs(sim::pc().x) < 10 && abs(sim::pc().y) < 10, "the cursor ends up where it was");
  live(playing({pause(3000)}));
  expect(sim::ledLight() >= 76 && sim::mostBlue() >= 45, "and the LED is purple even between tugs");
}

void playEnds() {
  live(playing({skip(10.1), pause(500), command("status"), skip(60)}));
  expect(sim::count("play time over") == 1 && sim::count("tug") >= 8 && sim::count("tug") < 40, "it is over after 10 minutes");
  std::string after = sim::since("status: up 10 min");
  expect(!after.empty() && sim::moods().back() != "mischievous" && after.find("tug") == std::string::npos && after.find("pc:") == std::string::npos, "and nothing moves for the hour after");
}

void playCaught() {
  live(playing({pause(5400), ON_PET, pause(600), shot("c2-caught"), pause(300)}));
  expect(sim::logged("gotcha, 1") && felt("happy") && !sim::logged("play time over"), "tapping the pet in time catches it, and play goes on");
}

void playHides() {   // different waits lead to different tricks
  apart([] {
    live(playing({pause(8600), shot("c3-after-a-tug"), pause(4000), shot("c3-escaped")}));
    expect(sim::count("hides") + sim::count("upside down") == 1, "after a tug, the pet hides or turns the screen over");
  });
  for (int i = 0; i < 6; i++)
    apart([i] {
      std::string name = "c4-after-a-tug-" + std::to_string(i);
      live(playing({pause(400 + i * 170), command("status"), skip(0.3 + i * 0.37), pause(300), shot(name.c_str())}));
    });
}

void playStops() {
  apart([] {
    live(playing({pause(2000), ON_PET, pause(20000)}));
    expect(sim::logged("play time over") && !sim::pc().moves, "a tap when nothing is going on ends play time");
  });
  apart([] {
    live(playing({pause(5400), BOOT_PRESS, skip(3)}));
    int moves = sim::pc().moves;
    expect(sim::logged("play time over") && sim::logged("control stopped") && sim::count("tug") == 1 && moves < 120 && sim::ledLight() == 0, "BOOT ends it at once, even during a tug");
  });
  apart([] {
    live(playing({pause(1000), OPEN_SETTINGS, pause(300), BOOT_PRESS, skip(3)}));
    expect(sim::logged("play time over") && !sim::pc().moves, "and even while a page covers pet");
  });
  apart([] {
    live(playing({pause(5400), computer(false), pause(500), computer(true), skip(2)}));
    expect(sim::logged("play time over") && sim::count("tug") == 1, "so does losing the computer");
  });
  apart([] {
    live(playing({pause(1000), command("focus 25"), skip(3)}));
    expect(sim::logged("play time over") && !sim::pc().moves, "and a focus session");
  });
  apart([] {
    live(playing({pause(1000), tap(200, 200), PLAY_TAB, START_PLAY, skip(3)}));
    expect(sim::logged("play time over") && !sim::pc().moves, "and the button that started it");
  });
}

void playWaits() {
  apart([] {
    live(playing({pause(1000), command("mood unwell"), pause(20000)}));
    expect(!sim::pc().moves, "no tugs while the pet has something else on its mind");
  });
  apart([] {
    live({light(0), clockAt(TUESDAY), computer(true), pause(9000), remind(TUESDAY + 16, "Tea"), command("room 4"), pause(2500), tap(200, 200), PLAY_TAB, pause(300), START_PLAY, pause(300), skip(5)});
    expect(sim::logged("play time") && sim::logged("reminder: Tea") && !sim::pc().moves, "or while a reminder is waiting");
  });
}

void playRefused() {
  apart([] {
    live({light(0), command("time 14:20"), command("room 4"), pause(2500), tap(200, 200), PLAY_TAB, pause(300), START_PLAY, skip(2)});
    expect(!sim::logged("play time"), "it can't start without a computer");
  });
  apart([] {
    live({light(100), command("time 23:30"), computer(true), pause(3000), command("room 4"), pause(2500), tap(200, 200), PLAY_TAB, pause(300), shot("c5-asleep"), START_PLAY, skip(2)});
    expect(!sim::logged("play time") && !sim::pc().moves, "or while the pet sleeps");
  });
  apart([] {
    live(playing({pause(200)}));
    expect(sim::logged("play time"), "only with the button");
  });
}

void playIntoNight() {
  live({light(0), command("time 22:25"), computer(true), pause(9000), command("room 4"), pause(2500), tap(200, 200), PLAY_TAB, pause(300), START_PLAY, skip(4), skip(3), pause(300)});
  expect(sim::logged("play time over") && sim::moods().back() == "asleep", "bedtime ends it");
}

// ---------------------------------------------------------------- the computer

const Step COMPUTER = tap(200, 200), RADIO = tap(40, 50), PANEL = tap(200, 50), RIGHT_CLICK = tap(60, 294), CLOSE = tap(180, 294);

// Opens something in the Workshop with a computer connected, does the steps, and stops there.
void control(const Step& thing, std::vector<Step> then, std::vector<Step> before = {}) {
  std::vector<Step> steps = {light(0), command("time 14:20"), computer(true), pause(200)};
  steps.insert(steps.end(), before.begin(), before.end());
  steps.insert(steps.end(), {command("room 4"), pause(2500), thing, pause(600)});
  steps.insert(steps.end(), then.begin(), then.end());
  live(steps);
}
bool nothingHeld() { return !sim::pc().left && !sim::pc().right && !sim::pc().key && !sim::pc().media; }

void whoIsConnected() {
  auto join = [](Peers& p, int h, uint32_t t) { p.meet(h, t); };
  auto check = [](Peers& p, int h, uint32_t t) { p.meet(h, t)->trusted = true; };
  auto keys = [](Peers& p, int h, uint32_t t) { p.meet(h, t)->listens = true; };
  std::vector<std::function<void(Peers&, int, uint32_t)>> news = {join, check, keys};
  std::vector<int> order = {0, 1, 2};
  bool always = true;
  do {
    Peers peers;
    for (int i : order) news[i](peers, 5, 100);
    const Peer* pc = peers.computer();
    always &= pc && pc->handle == 5 && pc->listens;
  } while (std::next_permutation(order.begin(), order.end()));
  expect(always, "a computer is recognised in whatever order the news arrives");

  Peers peers;
  join(peers, 1, 100), keys(peers, 1, 100);
  expect(!peers.computer(), "a device that hasn't entered the code never gets key presses");
  check(peers, 2, 200);
  expect(peers.computer() && peers.computer()->handle == 2, "one that has does, even if it never says it is listening");
  check(peers, 3, 300), keys(peers, 3, 300);
  expect(peers.computer()->handle == 3 && !peers.meet(4, 400), "one that listens comes first, and three is the most");
  peers.forgetGone([](uint16_t h) { return h == 2; });
  expect(peers.computer()->handle == 2 && !peers.find(1) && !peers.find(3) && peers.meet(4, 500), "devices that vanish make room again");
  peers.forget(2);
  expect(!peers.computer() && !peers.find(Peer::NOBODY) && !peers.meet(Peer::NOBODY, 1), "and nobody is left when the computer goes");
}

void naming() {
  expect(cleanName("  Sir   Hoots\n") == "Sir Hoots" && cleanName("Bartholomew the Third") == "Bartholomew" && cleanName("\xE3\x83\x8F  ").empty(), "names are tidied, and kept short enough for the screen");
  apart([] {
    live({light(0), command("time 14:20"), pause(300), OPEN_SETTINGS, pause(300), shot("d0-unnamed"), tap(120, 297), command("{\"name\":\"WWWWWWWWWWWW\"}"), pause(300), OPEN_SETTINGS, pause(300), shot("d1-long-name")});
    expect(sim::savedText("name") == "WWWWWWWWWWWW" && sim::logged("bluetooth name: WWWWWWWWWWWW") && told("\"name\":\"WWWWWWWWWWWW\""), "a name from the web page is kept, and other devices see it");
  });
  apart([] {
    live({light(0), command("time 14:20"), command("{\"name\":\" \"}"), pause(300)});
    expect(sim::savedText("name").empty() && sim::count("bluetooth name") == 0, "an empty one is refused");
  });
  apart([] {
    board::saveText("name", "Pip");
    live({light(100), command("time 23:30"), computer(true), pause(3000), command("{\"hello\":1}"), command("room 4"), pause(2500), tap(200, 200), tap(220, 18), pause(300), shot("d2-pip-asleep")});
    expect(told("\"name\":\"Pip\""), "and it is remembered after a restart");
  });
}

void pageOnSameLink() {   // the web page shares the mouse's connection
  Peers peers;
  Peer* pc = peers.meet(5, 100);
  pc->trusted = pc->listens = pc->page = true;
  pc->in = "{\"add\":{\"te";
  pc->out = "half of the last ans";
  pc->pageListens(false);
  expect(!pc->page && pc->in.empty() && pc->out.empty(), "closing the web page is noticed, though the computer stays connected");
  expect(peers.computer() == pc && pc->listens, "and the mouse carries on");
  pc->in = "{\"ta";
  pc->pageListens(true);
  expect(!pc->page && pc->in.empty(), "the next page starts afresh, and gets nothing before it says hello");
}

void workshop() {
  live({light(0), command("time 14:20"), computer(true), pause(6000), GO_RIGHT, GO_RIGHT, GO_RIGHT, pause(2500), shot("a0-workshop"), COMPUTER, pause(300), shot("a1-touchpad"), CLOSE, pause(300)});
  expect(sim::logged("room 4") && sim::count("touchpad opened") == 1 && sim::logged("touchpad closed"), "the computer in the Workshop opens the touchpad");
  expect(!sim::logged("pc: left") && !sim::pc().moves, "and opening and closing it does nothing on the computer");
}

void touchpadMoves() {
  control(COMPUTER, {drag(50, 150, 150, 150, 400), pause(600)});
  expect(sim::pc().x > 150 && sim::pc().x < 420 && abs(sim::pc().y) < 5, "sliding a finger moves the cursor");
  expect(!sim::logged("pc: left"), "without clicking");
}

void touchpadClicks() {
  control(COMPUTER, {tap(100, 150), pause(600), tap(100, 200), pause(600)});
  expect(sim::count("left button down") == 2 && sim::count("left button up") == 2 && !sim::pc().moves, "a tap clicks once, and doesn't move the cursor");
}

void touchpadDrags() {
  control(COMPUTER, {tap(60, 150), drag(60, 150, 160, 220, 500), pause(600)});
  expect(sim::count("left button down") == 2 && sim::pc().x > 100 && sim::pc().y > 70 && nothingHeld(), "a tap and then a slide drags, and lets go at the end");
}

void touchpadScrolls() {
  control(COMPUTER, {drag(216, 90, 216, 230, 700), pause(300)});
  expect(sim::pc().wheel <= -7 && sim::pc().wheel >= -10 && !sim::pc().moves, "the right edge scrolls");
}

void rightClicks() {
  control(COMPUTER, {RIGHT_CLICK, pause(300)});
  expect(sim::count("right button down") == 1 && !sim::logged("left button") && nothingHeld() && !sim::logged("touchpad closed"), "the button right-clicks");
}

void bootStops() {
  control(COMPUTER, {tap(60, 150), {Step::Boot, 60, 150, 600, ""}, pause(500)});
  expect(sim::count("left button down") == 2 && sim::logged("control stopped") && nothingHeld() && sim::logged("touchpad closed"), "BOOT stops a drag at once and lets go");
  expect(sim::ledLight() == 0, "and mutes everything");
}

void steadyPurple() {
  control(COMPUTER, {pause(500)}, {pause(9000)});
  expect(sim::ledLight() >= 76 && sim::mostBlue() >= 45, "the LED is purple while the pet controls the computer");
}

void notWithLedOff() {
  control(COMPUTER, {pause(500)}, {command("{\"set\":{\"led\":false}}")});
  expect(sim::ledLight() == 0, "but not if the LED is switched off");
}

void mediaKeys() {
  control(RADIO, {shot("a2-media"), tap(120, 87), pause(200), tap(40, 87), tap(196, 87), tap(60, 160), tap(178, 160), tap(120, 234), pause(200)});
  bool all = true;
  for (const char* code : {"media CD", "media B6", "media B5", "media EA", "media E9", "media E2"}) all &= sim::count(code) == 1;
  expect(all && nothingHeld(), "the radio's buttons press each media key once");
}

void volumeHeld() {
  control(RADIO, {{Step::Hold, 178, 160, 1600, ""}, pause(300)});
  expect(sim::count("media E9") >= 6 && sim::count("media E9") <= 10 && nothingHeld(), "holding the volume keeps going");
}

void shortcutKeys() {
  control(PANEL, {shot("a3-shortcuts"), tap(60, 72), tap(178, 72), tap(60, 128), tap(178, 128), tap(60, 184), tap(178, 184), tap(60, 240), tap(178, 240), pause(300)});
  bool all = sim::count("media E2") == 1;
  for (const char* code : {"key 80F", "key 807", "key 846", "key 81E", "key 81F", "key 820", "key 821"}) all &= sim::count(code) == 1;
  expect(all && nothingHeld(), "the panel presses each shortcut once and lets go");
}

void tabs() {
  control(COMPUTER, {tap(96, 18), tap(120, 87), tap(158, 18), tap(60, 72), tap(36, 18), tap(100, 150), pause(600), CLOSE, pause(300)});
  expect(sim::count("media CD") == 1 && sim::count("key 80F") == 1 && sim::count("left button down") == 1 && sim::logged("touchpad closed"), "the tabs lead from one to another");
}

void nobodyConnected() {
  live({light(0), command("time 14:20"), command("room 4"), pause(2500), COMPUTER, pause(500), shot("a4-no-computer"), tap(100, 150), pause(500)});
  expect(!sim::logged("pc: left") && sim::logged("touchpad opened"), "without a computer, the page says how to pair one");
  live({light(0), command("time 14:20"), command("room 4"), pause(2500), COMPUTER, pause(500), computer(true), pause(300), tap(100, 150), pause(600), computer(false), pause(300), tap(100, 150),
        pause(500), shot("a5-gone")});
  expect(sim::count("left button down") == 1, "and it notices one coming and going");
}

void badReception() {
  control(PANEL, {tap(60, 72), pause(900)}, {});
  int usual = sim::count("key 80F");
  sim::start({true, true, ""}, {light(0), command("time 14:20"), computer(true), command("room 4"), pause(2500), PANEL, pause(600), tap(60, 72), pause(900)}, OUT);
  sim::onStep([](size_t step) { if (step == 7) sim::failSends(6); });
  try { runPet(); } catch (sim::ScriptEnded&) {}
  expect(usual == 1 && sim::count("key 80F") == 1 && nothingHeld() && !sim::pc().lost, "a press gets through a moment of bad reception");
}

void noReception() {
  sim::start({true, true, ""}, {light(0), command("time 14:20"), computer(true), command("room 4"), pause(2500), COMPUTER, pause(600), tap(60, 150), drag(60, 150, 160, 220, 900), pause(3000)}, OUT);
  sim::onStep([](size_t step) { if (step == 9) sim::failSends(100000); });
  try { runPet(); } catch (sim::ScriptEnded&) {}
  expect(sim::pc().lost && nothingHeld(), "if a button can't be let go, the pet hangs up so that the computer lets go");
}

void neverByItself() {
  grown(20, 0);
  live({light(0), clockAt(TUESDAY), command("{\"set\":{\"forward\":2}}"), computer(true), caps(true), pause(500), caps(false), POKE, stroke(3000), command("room 1"), POKE, command("room 2"), pause(2000), POKE,
        command("room 3"), pause(2000), drag(120, 200, 180, 60, 150), pause(2000), command("room 4"), pause(2000), POKE, stroke(2000), OPEN_SETTINGS, tap(120, 297), skip(24 * 60)});
  expect(sim::logged("computer connected") && !sim::logged("pc:") && !sim::pc().moves && !sim::pc().wheel, "nothing else the pet does ever moves the mouse or presses a key");
}

void touchpadRests() {
  control(COMPUTER, {skip(4)});
  expect(sim::logged("touchpad closed"), "the touchpad closes after 3 minutes without a touch");
}

void touchpadStays() {
  control(COMPUTER, {skip(2), drag(50, 150, 150, 150, 400), skip(2), drag(50, 150, 150, 150, 400), pause(300)});
  expect(!sim::logged("touchpad closed"), "but stays open while it is used");
}

void reminderOverTouchpad() {
  live({light(0), clockAt(TUESDAY), computer(true), remind(TUESDAY + 60, "Take medicine"), command("room 4"), pause(2500), COMPUTER, pause(500), drag(50, 150, 150, 150, 400), skip(2.2), pause(500)});
  expect(sim::logged("touchpad closed") && sim::logged("reminder: Take medicine"), "a reminder still shows while the touchpad is open");
}

void pageStillAnswered() {
  control(COMPUTER, {command("{\"set\":{\"brightness\":60}}"), pause(300)});
  expect(told("\"brightness\":60") && !sim::logged("touchpad closed"), "and the web page still gets answers");
}

void capsLock() {
  live({light(0), command("time 14:20"), computer(true), pause(6500), POKE, skip(3), caps(true), pause(300), shot("a6-caps-lock"), caps(false), pause(300), shot("a7-caps-off")});
  expect(sim::count("caps lock on") == 1 && sim::count("caps lock off") == 1, "the pet notices Caps Lock");
}

void trackpadFeel() {
  auto slide = [](float speed) {   // pixels a second, for 100 pixels; returns how far the cursor went
    pet::Trackpad pad(200);
    Finger f;
    float went = 0, first = 0;
    f.down = f.pressed = true;
    f.at = {40, 100};
    uint32_t now = 1000;
    pad.follow(f, now);
    f.pressed = false;
    while (f.at.x < 140) {
      now += 10;
      f.at.x = 40 + (int)(speed * (now - 1000) / 1000);
      float dx = pad.follow(f, now).dx;
      if (!first) first = dx;
      went += dx;
    }
    return std::make_pair(went, first);
  };
  auto slow = slide(40), fast = slide(900);
  printf("  100 pixels move the cursor %.0f slowly and %.0f quickly\n", slow.first, fast.first);
  expect(slow.first > 85 && slow.first < 115 && slow.second <= 2, "a slow finger is precise, without a jump at the start");
  expect(fast.first > 250 && fast.first < 420, "and a fast one covers the screen");
}

void proudDay() {
  live({light(0), clockAt(TUESDAY), remind(TUESDAY + 10, "One"), remind(TUESDAY + 12, "Two"), skip(1.5), DONE, skip(1.5), DONE, pause(300)});
  expect(sim::moods() == Moods({"content", "happy", "proud"}), "finishing the last reminder of the day makes pet proud");
}

void glow() {
  Settings s;
  auto levelIn = [&](int darkness, int clock) {
    World w = {600000, clock, darkness};
    MoodEngine e;
    e.update(w);
    return screenLevel(w, e, s, 600000);
  };
  expect(levelIn(100, 720) < levelIn(50, 720) && levelIn(50, 720) < levelIn(0, 720), "a darker room makes a dimmer screen");
  expect(levelIn(0, 20 * 60) < levelIn(0, 720), "evenings are dimmer than days");

  int most = 0;   // flashes within any one second, in every mood
  for (int m = 0; m < MOODS; m++) {
    World w = {0, 720, 0};
    MoodEngine e;
    e.update(w);
    e.show((Mood)m, 0, 120000);
    std::vector<uint32_t> flashes;
    int low = 255, high = 0;
    for (w.now = 0; w.now < 60000; w.now += 10) {
      Colour c = ledColour(w, e, s);
      int v = c.r + c.g + c.b;
      if (v < low) low = high = v;
      if (v > high) high = v;
      if (high - low < 5) continue;   // too small to see
      if (v == high && (flashes.empty() || low >= 0)) {
        flashes.push_back(w.now);
        low = -1;                     // counted; wait for it to fall again
      }
      if (v < high - 4) low = high = v;
    }
    for (size_t i = 0; i < flashes.size(); i++) {
      size_t j = i;
      while (j < flashes.size() && flashes[j] < flashes[i] + 1000) j++;
      if ((int)(j - i) > most) most = j - i;
    }
  }
  printf("  most LED flashes in a second: %d\n", most);
  expect(most >= 1 && most <= 3, "no emotion flashes the LED more than three times a second");
}

const struct {
  const char* name;
  std::function<void()> run;
} SCENARIOS[] = {
    {"Daytime", daytime}, {"Grumpiness passes", grumpinessPasses}, {"Slow pokes", slowPokes}, {"Ignored for a day", ignoredForADay},
    {"Night", night}, {"Night, touched", nightPeek}, {"Woken up", wokenUp}, {"Tucked in", tuckedIn},
    {"Dark for a moment", darkRoomWithoutClock}, {"Night without a clock", nightWithoutClock}, {"Settings", settingsPage},
    {"Settings left open", settingsClose}, {"LED off", ledSwitch}, {"LED on again", ledSwitchBack}, {"LED stays off", ledStaysOff}, {"Battery saver", batterySaver}, {"Battery saver, touched", batterySaverWakes},
    {"Reminder", reminderDone}, {"Reminder, first minute", reminderWaitsAMinute}, {"No reminder", noReminder}, {"Reminder, touched early", reminderTouch},
    {"Reminder, ignored", reminderIgnored}, {"Reminder, later", reminderLater}, {"Reminder, returning", reminderLaterReturns},
    {"Reminder, long", reminderLong}, {"Reminder at night", quietHoursHold}, {"Reminder next morning", quietHoursEnd},
    {"Important reminder at night", quietHoursImportant}, {"Reminder, restarted", reminderSurvivesRestart}, {"No date", noDate},
    {"Reminder list", reminderList}, {"Web page", webPage}, {"Web page nonsense", webPageNonsense}, {"Pairing", pairingCode},
    {"Other quiet hours", otherQuietHours},
    {"Quiet button", quietButton}, {"Quiet button, later", quietEnds}, {"SD card", card}, {"Card trouble", cardTrouble}, {"Card trouble, not now", cardDismissed}, {"No card", neverHadACard},
    {"Every emotion", everyMood}, {"Long petting", longPetting}, {"Startled", surprised}, {"Startled, alone", surprisedAlone},
    {"Rooms", rooms}, {"Rooms at night", roomsAtNight}, {"Tasks", taskList}, {"Task undone", taskUndone}, {"Task limits", taskLimits},
    {"Tasks the next day", taskNextDay}, {"Timer", timerRuns}, {"Timer ends", timerEnds}, {"Timer ignored", timerIgnored},
    {"Catch", catching}, {"Treat", treat}, {"Lamp", lamp}, {"Lights out", lightsOut}, {"Sunrise alarm", sunriseAlarm}, {"Peekaboo", peekabooGame},
    {"Peekaboo, covered", peekabooCovered}, {"Room light off", roomLightOff},
    {"Growing", growing}, {"Natures", natures}, {"Ignored and growing", ignoredAndGrowing}, {"New trick", newTrick}, {"New outfit", newOutfit},
    {"Question ignored", questionIgnored}, {"Never asked", neverAsked}, {"Said no", saidNo}, {"New toy", newToy}, {"Paper plane", planeGame},
    {"Toys fly", toysFly}, {"Every trick", everyTrick}, {"Outfits", outfitsEverywhere}, {"Not unlocked", notYours}, {"High five", highFive},
    {"Tickling", tickling}, {"Short pat", shortPat}, {"Cuddly", cuddly}, {"Not yet cuddly", notYetCuddly}, {"Cheeky", cheeky}, {"Shy", shy}, {"Rough handling", roughHandling},
    {"Starts nothing", startsNothing}, {"Starts some", startsSome}, {"Starts play", startsPlay}, {"Accepts", acceptsInvitation},
    {"New at night", surpriseAtNight},
    {"Picked up", pickedUp}, {"Picked up everywhere", pickedUpEverywhere}, {"Left asleep", notPickedUp}, {"Too grumpy", grumpyNotPickedUp},
    {"Interrupted", interruptedCarry}, {"Dizzy", dizzy}, {"Not dizzy", notDizzy}, {"Not dizzy asleep", dizzyAsleep}, {"First times", firstTimes},
    {"Set on the pet", setOnPet}, {"Rings", ringsOnPet}, {"Removed on the pet", removedOnPet}, {"Changed mind", changedMind},
    {"Many reminders", manyReminders}, {"No date", clockWithoutDate}, {"Clock on the desk", clockOnDesk},
    {"Every sound", everySound}, {"Smooth", quietSoundsAreSmooth}, {"Rests low", restsLow}, {"Talks", talks}, {"Grumbles", grumbles}, {"Coos", coos}, {"Times kept", timesKept}, {"Never unasked", neverUnasked}, {"Who is connected", whoIsConnected}, {"Page on the same link", pageOnSameLink}, {"Naming", naming}, {"Workshop", workshop}, {"Touchpad moves", touchpadMoves}, {"Touchpad clicks", touchpadClicks},
    {"Touchpad drags", touchpadDrags}, {"Touchpad scrolls", touchpadScrolls}, {"Right click", rightClicks}, {"BOOT stops", bootStops}, {"Purple", steadyPurple}, {"Purple, LED off", notWithLedOff},
    {"Media keys", mediaKeys}, {"Volume held", volumeHeld}, {"Shortcuts", shortcutKeys}, {"Tabs", tabs}, {"No computer", nobodyConnected}, {"Bad reception", badReception},
    {"No reception", noReception}, {"Never by itself", neverByItself}, {"Touchpad rests", touchpadRests}, {"Touchpad stays", touchpadStays}, {"Reminder over touchpad", reminderOverTouchpad},
    {"Page over touchpad", pageStillAnswered}, {"Caps Lock", capsLock}, {"Trackpad", trackpadFeel}, {"Quiet at night", quietAtNight},
    {"Quiet without a clock", quietWithoutClock}, {"Volume off", volumeOff}, {"Hushed", hushButton}, {"Timer sound", timerSound},
    {"Focus", focusRuns}, {"Focus, then a break", focusBreak}, {"Focus holds back", focusHoldsBack}, {"Focus ends early", focusEndsEarly}, {"Focus undisturbed", focusUndisturbed},
    {"Focus at night", focusAtNight}, {"Focus ignored", focusIgnored}, {"Focus and timer", focusAndTimer}, {"When signs come", signTimes}, {"Signs off", signsOff}, {"Signs, no computer", signsAlone}, {"Break sign", breakSign},
    {"Stretch", stretches}, {"Bedtime sign", bedtimeSign}, {"How play goes", playTimes}, {"Play tugs", playTugs}, {"Play ends", playEnds}, {"Play, caught", playCaught}, {"Play, hiding", playHides},
    {"Play stops", playStops}, {"Play waits", playWaits}, {"Play refused", playRefused}, {"Play into the night", playIntoNight},
    {"Knocks", knocks}, {"No knock", noKnock}, {"No knock at night", noKnockAtNight},
    {"Welcome back", welcomeBack}, {"Welcome back at night", welcomeAtNight}, {"Proud", proudDay}, {"Light", glow},
};

}  // namespace

int main(int argc, char** argv) {
  std::filesystem::create_directories(OUT);
  if (argc > 1 && std::string(argv[1]) == "serve") {   // for testing the web page against
    sim::serve();
    if (argc > 2) board::saveText("growth", argv[2]);
    live({light(0)});
    return 0;
  }
  if (argc > 2 && std::string(argv[1]) == "only") {   // one scenario, in this process, for a debugger
    setvbuf(stdout, nullptr, _IOLBF, 0);
    for (auto& s : SCENARIOS)
      if (std::string(s.name) == argv[2]) s.run();
    return failures;
  }
  // Each scenario has its own process, because the pet's state is global. A few run at once.
  struct Run {
    pid_t child;
    FILE* output;
  };
  std::vector<Run> runs;
  std::map<pid_t, int> ended;
  size_t busy = 0, most = std::max(2u, std::thread::hardware_concurrency() / 2);
  auto waitForOne = [&] {
    int status = 0;
    pid_t child = wait(&status);
    ended[child] = status;
    busy--;
  };
  fflush(stdout);
  for (auto& s : SCENARIOS) {
    if (busy >= most) waitForOne();
    FILE* output = tmpfile();
    pid_t child = fork();
    if (child == 0) {
      dup2(fileno(output), 1);
      s.run();
      fflush(stdout);
      _exit(failures);
    }
    runs.push_back({child, output});
    busy++;
  }
  while (busy) waitForOne();
  int failed = 0;
  for (size_t i = 0; i < runs.size(); i++) {
    printf("\n%s\n", SCENARIOS[i].name);
    rewind(runs[i].output);
    char line[400];
    while (fgets(line, sizeof(line), runs[i].output)) fputs(line, stdout);
    int status = ended[runs[i].child];
    if (!WIFEXITED(status)) printf("FAIL  crashed\n");
    if (status) failed++;
  }
  printf("\n%s\n", failed ? "SOME CHECKS FAILED" : "all checks passed");
  return failed != 0;
}
