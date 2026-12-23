#include "ballgame.h"

#include <math.h>

namespace {

constexpr float SPEED = 18;                               // how fast the pet runs to fetch
constexpr float CHASE[] = {18, 8, 9};                   // and to catch each toy
constexpr float GRAVITY[] = {70, 60, 14}, FASTEST[] = {90, 90, 40};   // for each toy
constexpr int BOUNCES[] = {0, 2, 0};                      // off the floor
constexpr float REACH_TOP = 34, REACH_BOTTOM = 52;        // heights the pet can catch at
constexpr float MIDDLE = 14.5f;                           // from the pet's left edge to under the wings
constexpr float REACH = 3, PICKS_UP = 9;                  // how close the ball must be, in the air and on the floor
constexpr float HOLDS = 0.9f, REACTS = 0.2f;              // seconds

float within(float v, float low, float high) { return v < low ? low : v > high ? high : v; }

}  // namespace

void BallGame::rest() {
  state_ = Waiting;
  x_ = PLACE;
  y_ = GROUND;
  pet_ = BASE_X;
  streak_ = 0;
  caught_ = false;
}

void BallGame::setToy(Toy t) {
  toy_ = t;
  rest();
}

void BallGame::flick(float x, float y, float vx, float vy) {
  if (state_ == Fetching) return;   // The pet has gone to get it
  x_ = within(x, LEFT, RIGHT);
  y_ = within(y, TOP, GROUND - 4);
  float most = FASTEST[(int)toy_];
  vx_ = within(vx, -most, most);
  vy_ = within(vy, -most, most);
  bounces_ = BOUNCES[(int)toy_];
  flown_ = 0;
  state_ = Flying;
}

void BallGame::run(float towards, float step) {
  towards = within(towards, -7, 26);
  if (fabsf(towards - pet_) <= step) pet_ = towards;
  else pet_ += towards > pet_ ? step : -step;
}

float BallGame::landing() const {
  const float gravity = GRAVITY[(int)toy_];
  float drop = (REACH_TOP + REACH_BOTTOM) / 2 - y_;
  float under = vy_ * vy_ + 2 * gravity * drop;
  float t = under > 0 ? (-vy_ + sqrtf(under)) / gravity : 0;
  float x = x_ + vx_ * (t > 0 ? t : 0), width = RIGHT - LEFT;
  x = fmodf(fabsf(x - LEFT), 2 * width);   // it bounces off the walls
  return LEFT + (x > width ? 2 * width - x : x);
}

void BallGame::step(float dt) {
  switch (state_) {
    case Waiting:
      run(BASE_X, SPEED / 3 * dt);
      break;
    case Flying: {
      vy_ += GRAVITY[(int)toy_] * dt;
      x_ += vx_ * dt;
      y_ += vy_ * dt;
      if (x_ < LEFT) x_ = LEFT, vx_ = -vx_ * 0.8f;
      if (x_ > RIGHT) x_ = RIGHT, vx_ = -vx_ * 0.8f;
      if (y_ < TOP) y_ = TOP, vy_ = -vy_ * 0.5f;
      flown_ += dt;
      if (flown_ > REACTS) run(landing() - MIDDLE, CHASE[(int)toy_] * dt);
      bool near = fabsf(x_ - (pet_ + MIDDLE)) < REACH;
      if (near && vy_ > 0 && y_ >= REACH_TOP && y_ <= REACH_BOTTOM) {
        state_ = Holding;
        held_ = 0;
        streak_++;
        caught_ = true;
      } else if (y_ >= GROUND && bounces_ > 0) {
        bounces_--;
        y_ = GROUND;
        vy_ = -vy_ * 0.7f;
      } else if (y_ >= GROUND) {   // missed; no harm done
        y_ = GROUND;
        streak_ = 0;
        state_ = Fetching;
      }
      break;
    }
    case Fetching:
      run(x_ - MIDDLE, SPEED * dt);
      if (fabsf(x_ - (pet_ + MIDDLE)) < PICKS_UP) {
        state_ = Holding;
        held_ = 0;
      }
      break;
    case Holding:   // then rolls it back to its place
      x_ = pet_ + MIDDLE;
      y_ = REACH_BOTTOM - 1;
      held_ += dt;
      if (held_ < HOLDS) break;
      x_ = PLACE;
      y_ = GROUND;
      state_ = Waiting;
      break;
  }
}
