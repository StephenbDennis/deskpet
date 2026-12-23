// Catch: you flick the ball, and the pet dives for it. All in cells and seconds.
#pragma once
#include <stdint.h>

enum class Toy : uint8_t { Ball, StarBall, Plane };   // the star ball bounces, and the plane glides

class BallGame {
 public:
  static constexpr float LEFT = 1, RIGHT = 48, TOP = 0, GROUND = 58;   // where the ball's corner can be
  static constexpr float PLACE = 1;                                     // where the ball waits
  static constexpr int BASE_X = 9;                                      // where the pet waits

  void setToy(Toy t);
  Toy toy() const { return toy_; }
  void flick(float x, float y, float vx, float vy);
  void step(float seconds);
  void standAt(int x) { if (state_ == Waiting) pet_ = x; }   // walks back from there
  void rest();                       // everything back in its place

  bool playing() const { return state_ != Waiting; }
  bool holding() const { return state_ == Holding; }
  int ballX() const { return (int)x_; }
  int ballY() const { return (int)y_; }
  int petX() const { return (int)pet_; }
  bool goingLeft() const { return state_ == Flying && vx_ < 0; }
  int streak() const { return streak_; }
  bool justCaught() { bool c = caught_; caught_ = false; return c; }

 private:
  Toy toy_ = Toy::Ball;
  int bounces_ = 0;
  enum State { Waiting, Flying, Fetching, Holding } state_ = Waiting;
  float x_ = PLACE, y_ = GROUND, vx_ = 0, vy_ = 0, pet_ = BASE_X, held_ = 0, flown_ = 0;
  int streak_ = 0;
  bool caught_ = false;

  void run(float towards, float step);
  float landing() const;             // where the ball will come within reach
};
