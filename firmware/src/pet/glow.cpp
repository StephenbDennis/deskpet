#include "glow.h"

namespace {

constexpr uint32_t MINUTE = 60000;
constexpr uint32_t PEEK = 10000;   // a touch lights a sleeping screen for this long

int clampInt(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

int moodShare(Mood m, uint32_t felt) {
  switch (m) {
    case Mood::Excited: case Mood::Playful: case Mood::Proud: return 100;
    case Mood::Happy: case Mood::Curious: return 90;
    case Mood::Content: case Mood::Loving: case Mood::Worried: return 80;
    case Mood::Mischievous: return 70;
    case Mood::Grumpy: case Mood::Daydreaming: return 60;
    case Mood::Unwell: return 50;
    case Mood::Focused: case Mood::Wistful: return 40;
    case Mood::Startled: return 30 + clampInt(felt / 100, 0, 50);         // recovers over 5 seconds
    case Mood::Sleepy: return 60 - clampInt(felt / (30 * MINUTE / 40), 0, 40);   // to 20% over half an hour
    case Mood::Asleep: return 5;
  }
  return 80;
}

// A smooth rise and fall over `period`, from 0 to 1000.
int breath(uint32_t now, uint32_t period) {
  uint32_t t = now % period * 2000 / period;
  int up = t < 1000 ? t : 2000 - t;
  return up * up / 1000 * (3000 - 2 * up) / 1000;
}

Colour rainbow(uint32_t now, uint32_t period) {
  int t = now % period * 150 / period, part = t % 50;   // red to green to blue and back
  if (t < 50) return {(uint8_t)(50 - part), (uint8_t)part, 0};
  if (t < 100) return {0, (uint8_t)(50 - part), (uint8_t)part};
  return {(uint8_t)part, 0, (uint8_t)(50 - part)};
}

Colour dim(Colour c, int level, int limit) {   // level is out of 1000, limit out of 100
  auto scale = [&](int v) { return (uint8_t)((v * level * limit + 50000) / 100000); };
  return {scale(c.r), scale(c.g), scale(c.b)};
}

}  // namespace

int lightLimit(const World& w, Phase phase, const Settings& s) {
  int limit = clampInt(s.brightness, 10, 100);
  if (phase == Phase::Night) limit = limit * 15 / 100;
  else if (phase == Phase::Dusk || w.clock >= EVENING_START) limit = limit * 60 / 100;
  limit = limit * (100 - clampInt(w.darkness, 0, 100) * 60 / 100) / 100;   // down to 40% in the dark
  if (s.saver) limit /= 2;
  return clampInt(limit, 2, 100);
}

int sunrise(int seconds, int alarm) {
  constexpr int DAY = 86400, LENGTH = 600;
  if (alarm < 0) return 0;
  int since = (seconds - alarm * 60 + LENGTH + DAY) % DAY;   // counted from the first light
  if (since >= 2 * LENGTH) return 0;
  return since >= LENGTH ? 1000 : since * 1000 / LENGTH;
}

Colour sunriseColour(int dawn, const Settings& s) {
  if (!s.led) return {0, 0, 0};
  Colour c = {(uint8_t)(120 * dawn / 1000), (uint8_t)(70 * dawn / 1000 * dawn / 1000), (uint8_t)(30 * dawn / 1000 * dawn / 1000)};
  return dim(c, 1000, clampInt(s.brightness, 10, 100));
}

int screenLevel(const World& w, const MoodEngine& e, const Settings& s, uint32_t untouched) {
  bool peeking = untouched < PEEK;
  uint32_t felt = e.feltFor(w.now);
  if (e.mood() == Mood::Asleep && felt >= 10 * MINUTE && !peeking) return 0;
  if (s.saver && untouched >= 2 * MINUTE) return 0;
  int share = moodShare(e.mood(), felt);
  if (e.mood() == Mood::Asleep && peeking) share = 60;
  return clampInt(255 * lightLimit(w, e.phase(), s) / 100 * share / 100, 4, 255);
}

Colour ledColour(const World& w, const MoodEngine& e, const Settings& s) {
  if (!s.led) return {0, 0, 0};
  Colour c = {0, 0, 0};
  int level = 1000;
  uint32_t t = w.now, felt = e.feltFor(t);
  switch (e.mood()) {
    case Mood::Content: c = {0, 40, 8}; level = 200 + breath(t, 5000) * 8 / 10; break;
    case Mood::Happy: c = {50, 34, 0}; level = 300 + breath(t, 2000) * 7 / 10; break;
    case Mood::Excited: c = rainbow(t, 6000); break;
    case Mood::Playful: c = {60, 22, 0}; level = 200 + breath(t, 1200) * 8 / 10; break;
    case Mood::Mischievous: c = {34, 0, 50}; level = t % 5000 < 800 ? breath(t % 5000, 800) : 60; break;   // a glint; steady purple means control
    case Mood::Curious: c = {0, 40, 44}; level = breath(t, 3500); break;
    case Mood::Focused: c = {0, 3, 16}; break;
    case Mood::Proud: c = {60, 36, 0}; level = 500 + breath(t, 6000) / 2; break;
    case Mood::Loving:   // a heartbeat: two beats and a rest
      c = {56, 8, 24};
      level = 150 + (t % 1800 < 1000 ? breath(t % 1800, 500) * 85 / 100 : 0);
      break;
    case Mood::Sleepy: c = {40, 16, 0}; level = breath(t, 7000); break;
    case Mood::Asleep:   // one faint breath a minute
      c = {0, 0, 30};
      level = t % MINUTE < 4000 ? breath(t % MINUTE, 4000) : 0;
      break;
    case Mood::Daydreaming: c = {8, 8, 8}; break;
    case Mood::Wistful: c = {0, 4, 36}; level = 200 + breath(t, 9000) * 8 / 10; break;
    case Mood::Grumpy: c = {16, 0, 0}; break;
    case Mood::Worried:   // two slow pulses, then a rest
      c = {48, 20, 0};
      level = t % 6000 < 3000 ? breath(t % 6000, 1500) : 0;
      break;
    case Mood::Startled: c = {50, 50, 50}; level = felt < 400 ? breath(felt, 400) : 0; break;   // one blink, then dark
    case Mood::Unwell: c = {26, 34, 0}; level = t % 8000 < 1500 ? breath(t % 8000, 1500) : 0; break;
  }
  return dim(c, level, lightLimit(w, e.phase(), s));
}

Colour reminderColour(const World& w, const MoodEngine& e, const Settings& s) {
  if (!s.led) return {0, 0, 0};
  uint32_t t = w.now % 4000;
  return dim({0, 40, 50}, t < 2400 ? breath(t, 1200) : 0, lightLimit(w, e.phase(), s));
}

Colour doodleColour(const World& w, const MoodEngine& e, const Settings& s) {
  if (!s.led) return {0, 0, 0};
  uint32_t t = w.now % 4000;
  return dim({45, 40, 34}, t < 1200 ? breath(t, 600) : 0, lightLimit(w, e.phase(), s));
}

Colour controlColour(const World& w, const MoodEngine& e, const Settings& s) {
  if (!s.led) return {0, 0, 0};
  return dim({34, 0, 50}, 1000, lightLimit(w, e.phase(), s));
}
