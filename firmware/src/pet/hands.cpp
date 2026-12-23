#include "hands.h"

#include <stdio.h>

#include "../board.h"
#include "../deskpet_art.h"
#include "dreams.h"
#include "helper.h"
#include "sounds.h"
#include "ui.h"

namespace pet {
namespace {

constexpr uint32_t BEAT = 400, COUNT = 3 * BEAT;   // rock, paper, scissors
constexpr uint32_t SHOWS = 2200;                   // the two hands
constexpr uint32_t PATIENCE = 40000;               // then nobody is playing
constexpr uint32_t PEEKS = 1500, EVERY = 3200, GLIMPSE = 600;   // the tell: when it first comes, how often, and for how long
constexpr int WINS = 3;
constexpr int TOP = CARD_ROWS * 4, ROW = TOP + 50, SIZE = 72;    // the card, and the three hands on it

enum class Stage : uint8_t { Off, Waiting, Counting, Shown, Over } stage = Stage::Off;
uint32_t since = 0;
int mine = 0, yours = 0, result = 0;   // 0 rock, 1 paper, 2 scissors; and 0 a draw, 1 for you, 2 for the pet
int myWins = 0, yourWins = 0;

const Picture& handOf(int kind) { return kind == 0 ? hand_rock : kind == 1 ? hand_paper : hand_scissors; }

void turnTo(Stage next, uint32_t now) {
  stage = next;
  since = now;
  if (card == HANDS_CARD) showHands();
}

void nextRound(uint32_t now) {
  mine = randomBelow(3);
  mood.invite(now);          // eyes open, or there would be nothing to see in them
  turnTo(Stage::Waiting, now);
}

void begin(uint32_t now) {
  myWins = yourWins = 0;
  board::log("rock, paper, scissors");
  nextRound(now);
}

void stop(const char* why) {
  stage = Stage::Off;
  board::log("hands down: %s", why);
}

void judge(uint32_t now) {
  static const char* const NAMES[] = {"rock", "paper", "scissors"};
  result = (yours - mine + 3) % 3;
  if (result == 1) yourWins++;
  if (result == 2) myWins++;
  board::log("%s against its %s, %d to %d", NAMES[yours], NAMES[mine], yourWins, myWins);
  say(result == 0 ? Sound::Wonder : result == 1 ? Sound::Catch : Sound::Giggle);
  turnTo(Stage::Shown, now);
}

void finish(uint32_t now) {
  myWins == WINS ? mood.achieve(now) : mood.praise(now);
  kind(1);
  treated(Nature::Cheeky, 1);
  remember(Dream::Hands);
  turnTo(Stage::Over, now);
}

}  // namespace

void endHands(const char* why) {
  if (playingHands()) stop(why);
}

bool playingHands() { return stage != Stage::Off; }

void startHands(uint32_t now) {
  if (elsewhere() || card || focusing() || game.playing() || performing() || !cheerful()) return;
  begin(now);
}

void showHands() {
  char score[24];
  snprintf(score, sizeof(score), "You %d   Me %d", yourWins, myWins);
  const char* text = stage == Stage::Over      ? (myWins == WINS ? "I win!" : "You win!")
                     : stage == Stage::Shown   ? (result == 0 ? "A draw" : result == 1 ? "Your point" : "My point")
                     : stage == Stage::Counting ? "One, two, three"
                                               : "Pick one";
  g().startWrite();
  g().fillRect(0, TOP, 240, 320 - TOP, PAPER);
  g().fillRect(0, TOP, 240, 4, INK);
  line(score, TOP + 16);
  g().setFont(&fonts::DejaVu18);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(INK);
  g().drawString(text, 120, TOP + 36);
  if (stage == Stage::Over) {
    twoButtons("Done", "Again");
  } else {
    if (stage == Stage::Waiting) button(190, TOP + 9, 44, 26, "Stop");
    for (int i = 0; i < 3; i++) {
      if (stage != Stage::Waiting && i != yours) continue;
      int x = 6 + i * (SIZE + 6);
      g().fillRoundRect(x, ROW, SIZE, SIZE, 7, BUTTON);
      paint(handOf(i), x + 6, ROW + 6, 4);
    }
  }
  g().endWrite();
}

void tapHands(board::Point p) {
  const uint32_t now = world.now;
  lastFinger = now | 1;
  if (stage == Stage::Over && p.y >= BUTTONS - 6) {
    p.x < 120 ? stop("enough") : begin(now);
  } else if (stage == Stage::Waiting && p.y >= ROW - 4) {
    yours = p.x / 80;
    say(Sound::Boop);
    turnTo(Stage::Counting, now);
  } else if (stage == Stage::Waiting && p.x >= 180) {
    stop("enough");
  }
}

void followHands(uint32_t now) {
  if (!playingHands()) return;
  if ((card && card != HANDS_CARD) || room != Room::Playroom || elsewhere() || sign != Sign::None || isAsleep() || focusing() || world.dawn || !cheerful())
    return stop("something came up");
  const uint32_t t = now - since;
  switch (stage) {
    case Stage::Waiting:
      if (t >= PATIENCE) return stop("nobody is playing");
      if (t >= PEEKS && (t - PEEKS) % EVERY < GLIMPSE) lookToward(mine - 1, 1, 60);   // the hands lie below it, in this order
      break;
    case Stage::Counting:
      if (t >= COUNT) judge(now);
      break;
    case Stage::Shown:
      if (t < SHOWS) break;
      if (myWins == WINS || yourWins == WINS) finish(now);
      else nextRound(now);
      break;
    case Stage::Over:
      if (t >= PATIENCE / 2) stop("enough");
      break;
    case Stage::Off: break;
  }
}

int handsBeat() { return stage == Stage::Counting && (world.now - since) % BEAT < BEAT / 2 ? 2 : 0; }

void drawHand(int x, int floor) {
  if (stage == Stage::Counting) canvas.draw(hand_rock, x + 34, floor + 20 - 2 * handsBeat());
  if (stage != Stage::Shown) return;
  canvas.draw(handOf(mine), x + 34, floor + 16);
  if (result == 0) canvas.draw(symbol_question, x + 40, floor + 9);
  if (result == 1) canvas.draw(symbol_exclaim, x + 41, floor + 9);
  if (result == 2) canvas.draw(symbol_note, x + 40, floor + 10 - (int)(world.now - since) / 700);
}

}  // namespace pet
