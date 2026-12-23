#include "helper.h"

#include "../board.h"
#include "control.h"
#include "pages.h"
#include "scene.h"
#include "sounds.h"

namespace pet {

// ---------------------------------------------------------------- focus sessions

Countdown focus;
int focusMinutes = 0;

bool focusing() { return focus.set() && !focus.rang(world.now); }

void startFocus(int minutes) {
  world.now = board::now();
  stopPlay();
  stopStretch();
  sign = Sign::None;
  focusMinutes = minutes;
  focus.start(world.now, minutes * MINUTE);
  mood.beginFocus(world.now);
  walkIn(Room::Desk, 1);
  board::log("focus for %d minutes", minutes);
  tellPages = true;
}

void endFocus() {
  if (!focus.set()) return;
  bool early = focusing();
  focus.stop();
  if (early) {
    mood.endFocus(world.now, false);
    board::log("focus ended early");
  }
  tellPages = true;
}

void followFocus(uint32_t now) {
  static bool was = false;
  if (was && focus.rang(now)) {
    board::log("focus finished, %d minutes", focusMinutes);
    mood.endFocus(now, true);
    gotSomethingDone(true);
    announce(Sound::Timer);
  }
  was = focusing();
  if (focus.unanswered(now) >= 30 * MINUTE) focus.stop();   // nobody was there
}

// ---------------------------------------------------------------- signs

Sign sign = Sign::None;
int stretching = 0;

namespace {
constexpr uint32_t STRETCH_LASTS = 15000;   // each part, for a minute in all
Signs signs;
uint32_t stretchedSince = 0;
}  // namespace

void followSigns(uint32_t now) {
  if (sign != Sign::None && mood.mood() != Mood::Worried) sign = Sign::None;   // the minute is over, or something else came up
  if (stretching && now - stretchedSince >= STRETCH_LASTS) nextStretch(now);
  Mood m = mood.mood();
  bool calm = m == Mood::Content || m == Mood::Daydreaming || m == Mood::Wistful || m == Mood::Sleepy || m == Mood::Asleep;
  bool free = settings.signs && calm && !silenced && !card && !asking() && !stretching && !play.on() && !world.dawn && !finger.down && !performing();
  Sign wanted = signs.follow(now, control.ready(), isQuiet(world), free);
  if (wanted == Sign::None) return;
  sign = wanted;
  mood.worry(now);
  board::log("sign: %s", sign == Sign::Break ? "a break" : "bedtime");
}

void answerSign(uint32_t now) {
  bool stretch = sign == Sign::Break;
  sign = Sign::None;
  mood.calm(now);
  if (!stretch) return board::log("good night");
  stretching = 1;
  stretchedSince = now;
  board::log("stretching");
}

void nextStretch(uint32_t now) {
  stretchedSince = now;
  if (++stretching <= STRETCHES) return;
  stretching = 0;
  signs.rested(now);
  mood.praise(now);
  kind(1);
  board::log("stretched");
}

void stopStretch() { stretching = 0; }

// ---------------------------------------------------------------- play time

PlayTime play;

bool canPlay() { return control.ready() && !isAsleep() && !focusing(); }

void startPlay() {
  if (!canPlay()) return;
  world.now = board::now();
  stopStretch();
  sign = Sign::None;
  play.start(world.now);
  mood.setMischief(true);
  mood.calm(world.now);
  board::log("play time");
}

void stopPlay() {
  if (!play.on()) return;
  play.stop();
  if (control.active()) control.stop();
  if (petX() > 20) placePet(20);   // out from behind the edge
  mood.setMischief(false);
  board::log("play time over");
}

void followPlay(uint32_t now) {
  if (!play.on()) return;
  bool free = !card && !asking() && !world.dawn && !finger.down && !performing() && mood.mood() == Mood::Mischievous;
  bool was = play.tugging();
  if (!canPlay() || play.left(now) == 0) return stopPlay();   // the computer went, or the 10 minutes are over
  play.step(now, free, randomBelow(1u << 30));
  if (!play.tugging()) {
    if (was && play.loose()) board::log(play.hiding() ? "hides" : "upside down");
    if (control.active()) control.stop();
    return;
  }
  if (!was) {
    control.begin();
    board::log("tug");
  }
  float dx, dy;
  play.pull(now, dx, dy);
  control.move(dx, dy);
  control.flush();
}

}  // namespace pet
