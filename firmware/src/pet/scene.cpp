#include "scene.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../board.h"
#include "../deskpet_art.h"
#include "animation.h"
#include "decor.h"
#include "dreams.h"
#include "doodles.h"
#include "helper.h"
#include "hiding.h"
#include "hands.h"
#include "hop.h"
#include "sounds.h"

namespace pet {
namespace {

constexpr int WINDOW_X = 2, DREAM_X = 16;    // for looking out, and with room for a thought bubble
constexpr int PEEK_X = 38, HIDDEN_X = 46;    // behind the right edge of the screen

Animation body, backdrop, deskFront, tricks, held, ears;   // only what is on screen is kept in memory, and the tricks once used
bool useCard = false;                        // play animations from the memory card
bool saving = false, unwritten = false;      // Wi-Fi needs the memory; and another animal's drawings have to wait for it
bool cardNow() { return useCard && !saving; }

const Picture* const HOURGLASSES[] = {&hourglass_0, &hourglass_1, &hourglass_2, &hourglass_3};
const Picture* const NOTES[Tasks::MOST] = {&note_0, &note_1, &note_2, &note_3, &note_4};

constexpr int TRICKING = MOODS, HELD = MOODS + 1, EARS = MOODS + 2;   // the drawings after those of the moods
static_assert(POSES == MOODS + 3 && sizeof(animal_sheets) / sizeof(animal_sheets[0]) == ANIMALS, "every animal has every pose");

const Sheet& poseOf(int pose) { return *animal_sheets[(int)animal][pose]; }
const Picture& trickFrame(int i) { return tricks.load(poseOf(TRICKING), canvas, cardNow()), tricks.frame(i); }   // loads only what isn't there yet
const Picture& heldFrame(int i) { return held.load(poseOf(HELD), canvas, cardNow()), held.frame(i); }

struct Look {
  const Picture* eyes;   // null if they are part of the body
  int head;
};

const Look& lookOf(Mood m) {   // the same for every animal
  static const Look LOOKS[MOODS] = {
      {&eyes_open, 0},     // content
      {&eyes_happy, 0},    // happy
      {&eyes_wide, -1},    // excited
      {&eyes_open, 0},     // playful
      {&eyes_sly, 1},      // mischievous
      {nullptr, 0},        // curious
      {&eyes_open, 0},     // focused
      {&eyes_happy, -1},   // proud
      {&eyes_heart, 0},    // loving
      {&eyes_half, 1},     // sleepy
      {&eyes_closed, 2},   // asleep
      {&eyes_dreamy, 0},   // daydreaming
      {&eyes_aside, 1},    // wistful
      {&eyes_glare, 1},    // grumpy
      {&eyes_open, 0},     // worried
      {&eyes_wide, -2},    // startled
      {&eyes_tired, 2},    // unwell
  };
  return LOOKS[(int)m];
}

uint32_t changedAt = 0;   // when the pet last became another animal, or 0
constexpr uint32_t PUFF = 900;

struct Gaze {   // the eyes follow a finger, and linger where it was
  int x = 0, y = 0;
  uint32_t ends = 0;

  void follow(board::Point p, int petX, int petY, uint32_t now) {
    x = toward(p.x / 4 - petX - 20);
    y = toward(p.y / 4 - petY - 15);
    ends = now + 1500;
  }
  static int toward(int gap) { return gap < -6 ? -1 : gap > 6 ? 1 : 0; }
} gaze;

void drawEyes(const Picture& eyes, int x, int y, int head, int lookX = 0, int lookY = 0) {
  int grow = &eyes == &eyes_wide ? 1 : 0;   // these are a cell larger all round
  canvas.draw(eyes, x + 11 - grow + lookX, y + 12 - grow + head + lookY);
  canvas.draw(eyes, x + 24 - grow + lookX, y + 12 - grow + head + lookY);
}

void drawDigits(int x, int y, const char* text, uint16_t colour) {
  uint8_t c = canvas.colour(colour);
  for (; *text; text++) {
    if (*text == ':') {
      canvas.cell(x, y + 1, c);
      canvas.cell(x, y + 3, c);
      x += 2;
      continue;
    }
    for (int i = 0; i < 15; i++)
      if (digit_bits[*text - '0'] >> (14 - i) & 1) canvas.cell(x + i % 3, y + i / 3, c);
    x += 4;
  }
}

struct Performance {
  Trick trick = Trick::None;
  uint32_t began = 0;
  int goal = 0;           // where a vanished pet turns up again
  bool moved = false;
} act;

constexpr uint32_t LASTS[TRICKS] = {0, 1600, 1600, 1100, 3600, 2300, 3500};
constexpr int WAVING = 0, BACK = 1, UPRIGHT = 5, WINGS_UP = 6;   // frames of the tricks, where 2 to 4 are turned
constexpr int DIZZY = 2;   // frames of the held pet: two of kicking, then two of dizziness

struct Flight {
  enum { Grounded, Held, Falling } state = Grounded;
  float x = 0, y = 0;
  board::Point finger = {0, 0};
  bool landed = false;
} flight;

Outfit worn = Outfit::None;   // today, whatever was chosen

struct {
  Parcel state = Parcel::None;
  uint32_t since = 0;
} parcel;

void drawParcel(int floor) {   // it wriggles now and then, and jumps when somebody taps it
  const uint32_t t = world.now - parcel.since;
  int x = 12, y = floor + 11;
  if (t < 400) y -= lroundf(5 * sinf(t / 400.0f * 3.1416f));
  else if (t % 2200 < 700) x += t / 70 % 2 ? 1 : -1;
  canvas.draw(prop_parcel, x, y);
}

void drawOutfit(int x, int y, int head) {   // for a pet facing the front, or the back except for the scarf
  static const int8_t LOWER[ANIMALS] = {0, 0, 3, 0};   // hats, on a head that isn't the owl's
  y += head;
  if (worn != Outfit::Scarf) y += LOWER[(int)animal];
  switch (worn) {
    case Outfit::Scarf: return canvas.draw(prop_scarf, x + 7, y + 21);
    case Outfit::Hat: return canvas.draw(prop_hat, x + 10, y - 6);
    case Outfit::Crown: return canvas.draw(prop_crown, x + 12, y - 4);
    case Outfit::Wreath: return canvas.draw(prop_wreath, x + 9, y);
    case Outfit::SunHat: return canvas.draw(prop_sunhat, x + 6, y - 5);
    case Outfit::Acorn: return canvas.draw(prop_acorn, x + 9, y - 6);
    case Outfit::Bobble: return canvas.draw(prop_bobble, x + 9, y - 9);
    case Outfit::PartyHat: return canvas.draw(prop_partyhat, x + 12, y - 12);
    case Outfit::None:
    case Outfit::Season: return;
  }
}

struct Idle {   // the small things the pet does unprompted
  bool rushing = false;   // on the way into a room
  int x = 4, goal = 4, look = 0;
  uint32_t nextStep = 0, walked = 0, rests = 15000, nextBlink = 2000, nextLook = 6000, lookEnds = 0, nextYawn = 5000;

  void potter(uint32_t now) {   // somewhere new every so often
    if (x == goal && now - walked >= paced(rests)) {
      goal = randomBelow(13);
      walked = now;
      rests = 20000 + randomBelow(30000);
    }
    walk(now);
  }

  bool walkTo(int place, uint32_t now) {   // true on arrival
    goal = place;
    walk(now);
    return x == goal;
  }

  void walk(uint32_t now) {
    if (x == goal || !reached(now, nextStep)) return;
    x += goal > x ? 1 : -1;
    nextStep = now + (rushing ? 40 : abs(goal - x) > 16 ? 80 : 260);   // hurries when far away
    if (x == goal) rushing = false;
  }

  bool blinking(uint32_t now, uint32_t length) {
    if (!reached(now, nextBlink)) return false;
    if (now - nextBlink >= length) {
      nextBlink = now + 2500 + randomBelow(3000);
      return false;
    }
    return true;
  }

  int glance(uint32_t now) {
    if (reached(now, nextLook)) {
      look = randomBelow(2) ? 1 : -1;
      lookEnds = now + 1200;
      nextLook = now + 6000 + randomBelow(8000);
    }
    return reached(now, lookEnds) ? 0 : look;
  }

  bool yawning(uint32_t now) {
    if (!reached(now, nextYawn)) return false;
    if (now - nextYawn >= 1800) {
      nextYawn = now + 15000 + randomBelow(12000);
      return false;
    }
    return true;
  }
} idle;

const Sheet& sheetOf(Room r) {
  switch (r) {
    case Room::Bedroom: return sheet_bedroom;
    case Room::Desk: return sheet_desk;
    case Room::Playroom: return sheet_playroom;
    case Room::Workshop: return sheet_workshop;
    default: return sheet_living;
  }
}

struct Spot {
  int x, y;
};

Spot spotOf(Room r) {   // where the pet stands
  switch (r) {
    case Room::Bedroom: return {10, 27};
    case Room::Desk: return {6, 24};
    case Room::Playroom: return {BallGame::BASE_X, 31};
    case Room::Workshop: return {1, 30};
    default: return {4, 28};
  }
}

void loadArt(const Sheet& pose, Room r) {
  body.load(pose, canvas, cardNow());
  backdrop.load(sheetOf(r), canvas, cardNow());
  bool fine = body.fromCard() && backdrop.fromCard();
  if (r == Room::Desk) {
    deskFront.load(sheet_deskfront, canvas, cardNow());
    fine &= deskFront.fromCard();
  }
  if (!cardNow() || fine) return;
  board::log("memory card trouble, using the built-in pictures");
  useCard = false;
  cardFault = true;
}

void drawExcited(int x, int floor, uint32_t now, uint32_t felt) {
  bool flap = now / 130 % 2;
  if (felt < 3000) {   // a lap of the room
    float part = felt / 3000.0f * 6.2832f;
    x += lroundf(12 * sinf(part));
    int y = floor - lroundf(16 * sinf(part / 2));
    canvas.draw(body.frame(flap), x, y);
    drawEyes(eyes_wide, x, y, -1);
    drawOutfit(x, y, -1);
  } else if (felt < 5000) {   // and right up against the glass
    canvas.drawDouble(body.frame(0), -10, floor - 6);
    canvas.drawDouble(eyes_wide, -10 + 20, floor - 6 + 20);
    canvas.drawDouble(eyes_wide, -10 + 46, floor - 6 + 20);
  } else {
    bool hop = felt < 15000 && now / 250 % 2;
    canvas.draw(body.frame(hop ? 0 : 1), x, floor - hop);
    drawEyes(eyes_wide, x, floor - hop, -1);
    drawOutfit(x, floor - hop, -1);
    canvas.draw(symbol_spark, x + 2, floor + 6 - now / 400 % 2);
    canvas.draw(symbol_spark, x + 36, floor + 18 + now / 400 % 2);
  }
}

void drawStartled(int floor, uint32_t now, uint32_t felt) {
  int x = idle.x, y = floor;
  if (felt < 600) {   // jumps
    y -= 3;
    canvas.draw(symbol_exclaim, x + 1, y + 4);
  } else {            // hides past the edge of the screen, then peeks out
    if (felt < 4000) x = idle.x + (felt - 600) / 30;
    else x = HIDDEN_X - (felt - 4000) / 150;
    if (felt < 4000 && x > HIDDEN_X) x = HIDDEN_X;
    if (felt >= 4000 && x < PEEK_X) x = PEEK_X;
    if (felt >= 4000) idle.x = idle.goal = x;   // walks back from here afterwards
  }
  canvas.draw(body.frame(0), x, y);
  drawEyes(eyes_wide, x, y, -2, felt >= 4000 && now % 3000 < 1500 ? -1 : 0);
  drawOutfit(x, y, felt < 600 && worn != Outfit::Scarf ? -5 : -2);   // hats fly up
}

void drawTrick(int floor) {
  const uint32_t at = world.now - act.began;
  int x = idle.x;
  switch (act.trick) {
    case Trick::Wave: {
      int hop = at / 200 % 2;
      canvas.draw(trickFrame(WAVING), x, floor - hop);
      drawOutfit(x, floor - hop, 0);
      if (hop) canvas.draw(symbol_spark, x + 38, floor + 12);
      break;
    }
    case Trick::Twirl: {
      bool back = at / 160 % 2;
      canvas.draw(trickFrame(back ? BACK : UPRIGHT), x, floor);
      if (!back || worn != Outfit::Scarf) drawOutfit(x, floor, 0);
      break;
    }
    case Trick::Somersault: {   // out of the hat, and back into it
      float part = (float)at / LASTS[(int)Trick::Somersault];
      int turned = (int)(part * 4), lift = lroundf(16 * sinf(part * 3.1416f));
      canvas.draw(trickFrame(turned == 0 ? UPRIGHT : 1 + turned), x, floor - lift);
      if (turned == 0) drawOutfit(x, floor - lift, 0);
      else if (worn != Outfit::Scarf) drawOutfit(x, floor - lift / 2 - 4, 0);
      break;
    }
    case Trick::Juggling:
      canvas.draw(trickFrame(WINGS_UP), x, floor);
      drawOutfit(x, floor, 0);
      for (int i = 0; i < 3; i++) {
        float turn = at / 190.0f + i * 2.0944f;
        canvas.draw(prop_cookie, x + 15 + lroundf(18 * cosf(turn)), floor + 1 + lroundf(12 * sinf(turn)));
      }
      break;
    case Trick::Vanishing: {
      if (at >= 1000 && !act.moved) {
        act.moved = true;
        if (room == Room::Living) idle.x = idle.goal = x = act.goal;
      }
      bool there = at < 250 || at >= 1950;
      if (there) {
        canvas.draw(trickFrame(UPRIGHT), x, floor);
        drawOutfit(x, floor, 0);
      }
      if (at < 600 || at >= 1500) canvas.draw(prop_smoke, x + 2, floor + 6 - (int)(at < 600 ? at : at - 1500) / 200);
      break;
    }
    case Trick::Dizzy: {
      int sway = lroundf(2 * sinf(at / 180.0f));
      canvas.draw(heldFrame(DIZZY + at / 220 % 2), x + sway, floor);
      drawOutfit(x + sway, floor, 0);
      for (int i = 0; i < 3; i++) {   // stars going round
        float turn = at / 260.0f + i * 2.0944f;
        canvas.draw(symbol_spark, x + 18 + lroundf(15 * cosf(turn)), floor + 1 + lroundf(3 * sinf(turn)));
      }
      break;
    }
    case Trick::None: break;
  }
}

// Shows how it's done.
void drawStretch(int floor) {
  const uint32_t now = world.now;
  const int x = 10;
  bool slow = now % 4000 >= 2000;
  switch (stretching) {
    case 1:   // reaches up
      slow = now % 4000 >= 1000;
      canvas.draw(trickFrame(slow ? WINGS_UP : UPRIGHT), x, floor - slow);
      drawOutfit(x, floor - slow, 0);
      break;
    case 2: {   // rolls its shoulders
      int sway = lroundf(2 * sinf(now / 600.0f)), lift = lroundf(1 + cosf(now / 600.0f));
      canvas.draw(trickFrame(UPRIGHT), x + sway, floor - lift);
      drawOutfit(x + sway, floor - lift, 0);
      break;
    }
    case 3:   // looks out of the window
      canvas.draw(trickFrame(BACK), x, floor);
      if (worn != Outfit::Scarf) drawOutfit(x, floor, 0);
      break;
    default:   // breathes
      canvas.draw(body.frame(slow), x, floor);
      drawEyes(eyes_closed, x, floor, slow);
      drawOutfit(x, floor, slow);
  }
}

// Hangs from the finger, or flutters down after it lets go.
void drawAloft(int floor) {
  const uint32_t now = world.now;
  if (flight.state == Flight::Held) {
    float x = flight.finger.x / 4 - 20, y = flight.finger.y / 4 - 6;   // held just above the head
    if (y > floor - 4) y = floor - 4;
    if (y < -4) y = -4;
    flight.x += (x - flight.x) * 0.35f;
    flight.y += (y - flight.y) * 0.35f;
  } else {
    flight.y += 1.6f;
    if (flight.y >= floor) {
      flight.state = Flight::Grounded;
      flight.landed = true;
      flight.y = floor;
      int x = lroundf(flight.x);
      idle.x = idle.goal = x < 0 ? 0 : x > 20 ? 20 : x;
      idle.rushing = false;
      game.standAt(idle.x);
    }
  }
  int x = lroundf(flight.x), y = lroundf(flight.y);
  if (flight.state == Flight::Falling) x += now / 160 % 2;
  canvas.draw(heldFrame(now / (flight.state == Flight::Held ? 260 : 90) % 2), x, y);
  drawOutfit(x, y, 0);
}

void drawPet(Room shown, int floor) {
  uint32_t now = world.now, felt = mood.feltFor(now);
  Mood m = mood.mood();
  const Look& look = lookOf(m);
  const int spot = spotOf(shown).x;
  const bool living = shown == Room::Living;
  if (shown == Room::Playroom) idle.x = idle.goal = game.petX();
  else if (!living) idle.walkTo(spot, now);
  else if (idle.rushing) idle.walk(now);   // finish coming in, whatever the mood

  if (flight.state != Flight::Grounded) return drawAloft(floor);
  if (stretching && card <= STRETCH_CARD) return drawStretch(floor);
  if (performing()) return drawTrick(floor);
  if (world.capsLock && cheerful() && card != HANDS_CARD) {   // so much shouting
    ears.load(poseOf(EARS), canvas, cardNow());
    canvas.draw(ears.frame(now % 1600 >= 800), idle.x, floor);
    return;
  }

  int breath = now % 3200 >= 1600, lookX = 0, lookY = 0;
  bool blink = m != Mood::Asleep && idle.blinking(now, m == Mood::Sleepy ? 700 : 140);
  const Picture* eyes = blink && look.eyes ? &eyes_closed : look.eyes;
  if (shown == Room::Playroom && game.playing()) gaze.follow({(game.ballX() + 6) * 4, (game.ballY() + 6) * 4}, idle.x, floor, now);
  if (!blink && !reached(now, gaze.ends)) lookX = gaze.x, lookY = gaze.y;

  // The usual pose: breathing, with eyes that look around
  auto stand = [&](int x, int y, int frame) {
    canvas.draw(body.frame(frame), x, y);
    if (eyes) drawEyes(*eyes, x, y, look.head + frame, lookX, lookY);
    if (m != Mood::Sleepy && m != Mood::Unwell) drawOutfit(x, y, look.head + frame);
  };
  if (card == HANDS_CARD) {
    stand(idle.x, floor - handsBeat(), 0);
    return drawHand(idle.x, floor);
  }
  if (showsMade()) {
    drawMade(idle.x, floor, true);
    stand(idle.x, floor, breath);
    return drawMade(idle.x, floor, false);
  }

  switch (m) {
    case Mood::Content: {
      if (living) idle.potter(now);
      bool walking = idle.x != idle.goal;
      const Nature nature = growth.nature();
      const bool whim = !walking && !finger.down && now % 24000 < 2400;   // a hint of character now and then
      if (walking) lookX = idle.goal > idle.x ? 1 : -1;
      else if (!lookX && !lookY && !blink) lookX = idle.glance(now);
      if (nature == Nature::Shy && finger.down) lookX = -lookX, lookY = 1;   // can't quite look at you
      if (nature == Nature::Cheeky && whim) eyes = &eyes_sly, lookX = 0;
      if (nature == Nature::Shy && whim) eyes = &eyes_aside, lookX = 0;
      stand(idle.x, floor - (walking ? idle.x & 1 : 0), walking ? 0 : breath);
      if (nature == Nature::Cheeky && whim) canvas.draw(symbol_glint, idle.x, floor + 4);
      if (nature == Nature::Cuddly && whim) canvas.draw(symbol_heart, idle.x + 1, floor + 9 - (int)(now % 24000 / 400));
      break;
    }
    case Mood::Happy: {   // hops at first, then now and again
      bool hopping = felt < 6000 || felt % 15000 < 2000;
      int beat = hopping ? now / 250 % 2 : 0, x = idle.x;
      if (mood.tickled(now)) x += now / 80 % 2 ? 1 : -1, beat = now / 160 % 2;   // helpless giggles
      canvas.draw(body.frame(beat), x, floor - beat);
      drawEyes(eyes_happy, x, floor - beat, 0);
      drawOutfit(x, floor - beat, 0);
      if (hopping) canvas.draw(symbol_note, idle.x + 1, floor + 6 - (int)(now % 2000 / 400));
      break;
    }
    case Mood::Excited: drawExcited(idle.x, floor, now, felt); break;
    case Mood::Playful: {   // wiggles beside a bouncing ball
      int t = now % 900, height = 6 - 6 * (t - 450) * (t - 450) / (450 * 450);
      stand(idle.x + now / 350 % 2, floor, 0);
      if (shown != Room::Playroom) canvas.draw(prop_ball, idle.x + 33, floor + 28 - height);
      break;
    }
    case Mood::Mischievous:
      if (living) {   // comes out where it can be seen
        if (idle.x > 12) idle.goal = 8;
        idle.walk(now);
      }
      stand(idle.x, floor, breath);
      if (now % 5000 < 800) canvas.draw(symbol_glint, idle.x, floor + 4);
      break;
    case Mood::Curious:   // the head is tilted, so the eyes are part of the body
      canvas.draw(body.frame(blink), idle.x, floor);
      drawOutfit(idle.x, floor, 0);
      if (now % 1600 < 1200) canvas.draw(symbol_question, idle.x + 1, floor + 3);
      break;
    case Mood::Focused: stand(idle.x, floor, breath); break;
    case Mood::Proud:
      eyes = &eyes_happy;
      stand(idle.x, floor, breath);
      canvas.draw(prop_trophy, idle.x + 12, floor + 21);
      canvas.draw(symbol_spark, now / 600 % 2 ? idle.x + 2 : idle.x + 36, floor + (now / 600 % 2 ? 7 : 14));
      break;
    case Mood::Loving:   // leans into the finger
      eyes = &eyes_heart;
      lookY = 0;
      stand(idle.x + lookX, floor, breath);
      canvas.draw(symbol_heart, idle.x + 1, floor + 9 - (int)(now % 2400 / 400));
      canvas.draw(symbol_heart, idle.x + 36, floor + 17 - (int)((now + 1200) % 2400 / 400));
      break;
    case Mood::Sleepy:
      lookX = lookY = 0;
      if (idle.yawning(now)) {
        canvas.draw(body.frame(2), idle.x, floor);
        drawEyes(eyes_closed, idle.x, floor, 1);
      } else {
        stand(idle.x, floor, now % 4400 >= 2200);
      }
      break;
    case Mood::Asleep: {
      int slow = now % 5000 >= 2500;
      canvas.draw(body.frame(slow), spot, floor);
      drawEyes(eyes_closed, spot, floor, 2 + slow);
      if (now % 5000 >= 1200) canvas.draw(symbol_small_z, 6, floor + 13);
      if (now % 5000 >= 2400) canvas.draw(symbol_big_z, 2, floor + 6);
      if (!card) drawDream();
      break;
    }
    case Mood::Daydreaming: {
      bool there = idle.walkTo(living ? DREAM_X : spot, now);
      stand(idle.x, floor, there ? breath : 0);
      if (there && now % 14000 < 10000) canvas.draw(prop_thought, idle.x - 14, floor - 14);
      break;
    }
    case Mood::Wistful: {   // tea by the window
      bool there = idle.walkTo(living ? WINDOW_X : spot, now);
      stand(idle.x, floor, there ? breath : 0);
      canvas.draw(prop_cup, idle.x + 14, floor + 27);
      canvas.draw(symbol_steam, idle.x + 16, floor + 23 - now / 700 % 2);
      canvas.draw(symbol_steam, idle.x + 21, floor + 22 + now / 700 % 2);
      break;
    }
    case Mood::Grumpy:   // a glare, and then the cold shoulder
      if (felt < TURNS_AWAY) {
        canvas.draw(body.frame(0), idle.x, floor);
        drawEyes(eyes_glare, idle.x, floor, 1);
        drawOutfit(idle.x, floor, 1);
        if (now % 1000 < 700) canvas.draw(symbol_puff, idle.x + 2, floor + 5);
      } else {
        canvas.draw(body.frame(now % 4000 >= 2000 ? 2 : 1), idle.x, floor);
        if (worn != Outfit::Scarf) drawOutfit(idle.x, floor, 0);
      }
      break;
    case Mood::Worried:   // paces, or holds up a sign
      if (sign != Sign::None) {
        if (!idle.rushing) idle.goal = idle.x;   // stands still, once it is in the room
        stand(idle.x, floor, breath);
        canvas.draw(sign == Sign::Break ? prop_breaksign : prop_bedsign, idle.x + 8, floor + 19);
        break;
      }
      if (idle.x == idle.goal) idle.goal = idle.x < 6 ? 10 : 2;
      idle.walk(now);
      stand(idle.x, floor, 0);
      canvas.draw(symbol_drop, idle.x + 34, floor + 8 + (int)(now % 2000 / 500));
      break;
    case Mood::Startled: drawStartled(floor, now, felt); break;
    case Mood::Unwell:
      stand(idle.x, floor, breath);
      canvas.draw(prop_thermometer, idle.x + 21, floor + 19 + breath);
      break;
  }
  if (finger.down && card != HANDS_CARD) gaze.follow(finger.at, idle.x, floor, now);

  bool calm = m == Mood::Content || m == Mood::Happy || m == Mood::Curious || m == Mood::Playful;
  if (holdsLetter()) canvas.draw(prop_letter, idle.x + 11, floor + 21);
  else if (timer.set() && shown != Room::Desk && calm && !mood.tickled(now)) canvas.draw(*HOURGLASSES[timer.sand(now)], idle.x + 15, floor + 24);
  if (ateAt && now - ateAt < 2500) {   // a treat, in two bites
    if (now - ateAt < 1200) canvas.draw(prop_cookie, idle.x + 15, floor + 18);
    else canvas.draw(symbol_heart, idle.x + 1, floor + 8 - (int)(now - ateAt - 1200) / 300);
  }
}

void drawNotes() {   // a sticky note for each open task
  int open = tasks.open();
  for (int i = 0; i < open; i++) canvas.draw(*NOTES[i], 45, open > 3 ? 3 + 7 * i : 5 + 9 * i);
}

void drawTime(Room shown) {
  uint32_t left = focusing() ? focus.left(world.now) : timer.left(world.now);
  char text[8];
  if (shown == Room::Desk && left) {   // minutes and seconds, rounded up
    unsigned seconds = (left + 999) / 1000;
    snprintf(text, sizeof(text), "%02u:%02u", seconds / 60 % 100, seconds % 60);
  } else if (world.clock >= 0) {
    snprintf(text, sizeof(text), "%02d:%02d", world.clock / 60 % 24, world.clock % 60);
  } else {
    return;
  }
  drawDigits(21, shown == Room::Desk ? 71 : 73, text, isAsleep() && shown == Room::Bedroom && !lampLit && world.dawn < 500 ? 0xBD9B : 0xFFFF);
}

}  // namespace

namespace {
constexpr int COLOURS = sizeof(deskpet_palette) / sizeof(deskpet_palette[0]);

void installPoses() {   // of this animal only, as the card is slow
  for (const Sheet* sheet : animal_sheets[(int)animal]) installSheet(*sheet, deskpet_palette, COLOURS, ART_VERSION);
}
}  // namespace

void changeLooks() {
  if (cardNow()) installPoses();
  else unwritten = useCard;
  changedAt = board::now() | 1;
}

void saveMemory(bool on) {
  saving = on;
  if (on)
    for (Animation* a : {&body, &backdrop, &deskFront, &tricks, &held, &ears}) a->unload();
  else if (unwritten && useCard) installPoses();
  if (!on) unwritten = false;
}

void paint(const Picture& p, int x, int y, int scale) {
  for (int j = 0; j < p.h; j++)
    for (int i = 0, end; i < p.w; i = end) {   // in runs of one colour
      uint8_t c = p.cells[j * p.w + i];
      for (end = i + 1; end < p.w && p.cells[j * p.w + end] == c;) end++;
      if (c) board::screen().fillRect(x + scale * i, y + scale * j, scale * (end - i), scale, deskpet_palette[c]);
    }
}

void drawPortrait(Animal a, int x, int y) {
  board::screen().startWrite();
  paint(animal_sheets[(int)a][(int)Mood::Content]->frames[0], x, y, 2);
  paint(eyes_open, x + 22, y + 24, 2);
  paint(eyes_open, x + 48, y + 24, 2);
  board::screen().endWrite();
}

void lookToward(int x, int y, uint32_t lasts) {
  gaze.x = x;
  gaze.y = y;
  gaze.ends = world.now + lasts;
}

board::Point looksToward() { return reached(world.now, gaze.ends) ? board::Point{0, 0} : board::Point{gaze.x, gaze.y}; }

void installArt() {
  canvas.setPalette(deskpet_palette);
  useCard = board::cardReady();
  if (useCard) {
    for (const Sheet* sheet : room_sheets) installSheet(*sheet, deskpet_palette, COLOURS, ART_VERSION);
    installPoses();
    if (!board::loadNumber("card", 0)) board::saveNumber("card", 1);
  }
  cardFault = !useCard && board::loadNumber("card", 0);   // a pet that never had a card is fine without
  board::log("animations: %s", useCard ? "from the card" : "built in");
}

bool cheerful() {
  switch (mood.mood()) {
    case Mood::Content:
    case Mood::Happy:
    case Mood::Playful:
    case Mood::Mischievous:
    case Mood::Proud:
    case Mood::Loving:
      return true;
    case Mood::Excited: return mood.feltFor(world.now) >= 5000;   // after coming off the glass
    default: return false;
  }
}

bool performing() { return act.trick != Trick::None && world.now - act.began < LASTS[(int)act.trick] && cheerful(); }

void perform(Trick t) {
  t == Trick::Dizzy ? heldFrame(0) : trickFrame(0);   // now, so that it starts smoothly
  act.trick = t;
  act.began = world.now;
  act.goal = randomBelow(13);
  act.moved = false;
  static const Sound SOUNDS_OF[TRICKS] = {Sound::Chirp, Sound::Chirp, Sound::Whoosh, Sound::Whee, Sound::Juggle, Sound::Poof, Sound::Wobble};
  say(SOUNDS_OF[(int)t]);
}

void drawHead(int x, int y, bool blink) {
  const Look& look = lookOf(mood.mood());
  canvas.draw(body.frame(0), x, y);
  if (look.eyes) drawEyes(blink ? eyes_closed : *look.eyes, x, y, look.head);
  drawOutfit(x, y, look.head);
}

bool lift() {
  switch (mood.mood()) {
    case Mood::Asleep:
    case Mood::Sleepy:
    case Mood::Grumpy:
    case Mood::Startled:
    case Mood::Focused:
    case Mood::Unwell:
      return false;
    case Mood::Excited:
      if (!cheerful()) return false;   // still flying about
      break;
    default:
      break;
  }
  if (card || performing() || flight.state != Flight::Grounded || game.playing()) return false;
  heldFrame(0);
  flight.state = Flight::Held;
  flight.landed = false;
  flight.x = idle.x;
  flight.y = spotOf(room).y;
  return true;
}

void carry(board::Point p) { flight.finger = p; }

void letGo() {
  if (flight.state == Flight::Held) flight.state = Flight::Falling;
}

bool justLanded() {
  bool landed = flight.landed;
  flight.landed = false;
  return landed;
}

board::Point petCentre() { return {(idle.x + 20) * 4, (spotOf(room).y + 18) * 4}; }

int petX() { return idle.x; }
void placePet(int x) {
  idle.x = idle.goal = x;
  idle.rushing = false;
}

void showParcel(Parcel p) {
  parcel.state = p;
  parcel.since = world.now;
}

void walkIn(Room r, int from) {
  room = r;
  roomSince = world.now;
  flight.state = Flight::Grounded;
  game.rest();
  idle.goal = spotOf(r).x;
  idle.x = from < 0 ? -34 : 54;
  idle.rushing = true;
}

void drawScene(bool everything) {
  uint32_t now = world.now;
  Mood m = mood.mood();
  Room shown = !card || card == HANDS_CARD ? room : card == INTRO_CARD ? Room::Living : isAsleep() ? Room::Bedroom : Room::Living;
  bool evening = mood.phase() != Phase::Day || (world.clock >= 0 && (world.clock >= EVENING_START || world.clock < EVENING_END));
  if (world.dawn >= 500) evening = false;   // the sunrise alarm
  loadArt(poseOf((int)m), shown);
  worn = dressed();

  int view = evening ? 1 : 0;
  if (shown == Room::Playroom || shown == Room::Workshop) view = 0;
  if (shown == Room::Bedroom) view = !evening ? 2 : lampLit ? 1 : 0;
  canvas.draw(backdrop.frame(view), 0, 0);
  drawOutside(shown, evening);
  if (shown == Room::Living) {
    if (party()) drawBunting();
    drawNotes();
  }
  if (shown == Room::Playroom) {
    canvas.draw(treats ? jar_full : jar_empty, 1, 38);
    canvas.draw(prop_box, 45, 68);
    canvas.draw(prop_hands, 3, 6);
    if (hasPicture()) drawPicture();
  }

  if (parcel.state == Parcel::Closed) drawParcel(CARD_ROWS - 40);
  else if (petIn(shown)) drawPet(shown, card ? CARD_ROWS - 40 : spotOf(shown).y);
  else if (hiding()) drawHidden(shown);
  else if (away()) drawBackSoon(shown);
  if (parcel.state == Parcel::Open) canvas.draw(prop_parcelopen, idle.x + 2, CARD_ROWS - 29);
  if (isWithin(PUFF, changedAt, now) && petIn(shown)) canvas.draw(prop_smoke, idle.x + 2, (card ? CARD_ROWS - 40 : spotOf(shown).y) + 6 - (int)(now - changedAt) / 150);

  if (shown == Room::Living && !card) {
    if (party()) drawCake();
    if (paperHere()) drawPaper();
  }
  if (shown == Room::Desk) {
    canvas.draw(deskFront.frame(0), 0, 0);
    canvas.draw(*HOURGLASSES[timer.set() ? timer.sand(now) : focusing() ? focus.sand(now) : 0], 45, 48);
  }
  if (shown == Room::Playroom) {
    const Picture& plane = game.goingLeft() ? prop_plane_left : prop_plane;
    canvas.draw(game.toy() == Toy::Ball ? prop_ball : game.toy() == Toy::StarBall ? prop_starball : plane, game.ballX(), game.ballY());
    char streak[8];
    snprintf(streak, sizeof(streak), "%d", game.streak());
    if (game.streak() > 1) drawDigits(game.streak() > 9 ? 26 : 28, 4, streak, 0xFFFF);
  }
  bool onGlass = m == Mood::Excited && mood.feltFor(now) >= 3000 && mood.feltFor(now) < 5000 && petIn(shown);
  if (!onGlass) drawTime(shown);
  if (now - roomSince < 2500 && roomSince)   // which room this is
    for (int i = 0; i < ROOMS; i++) canvas.cell(22 + i * 4, 79, canvas.colour(i == (int)shown ? 0xFFFF : 0x4208));
  drawConfetti();
  canvas.show(board::screen(), everything, card ? CARD_ROWS : Canvas::H);
}

}  // namespace pet
