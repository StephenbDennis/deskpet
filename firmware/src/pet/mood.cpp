#include "mood.h"

namespace {

constexpr uint32_t SECOND = 1000, MINUTE = 60 * SECOND, HOUR = 60 * MINUTE;
constexpr uint32_t GOOD_LASTS = 2 * MINUTE, STARTLED_LASTS = 20 * SECOND, GRUMPY_LASTS = 5 * MINUTE, WOKEN_LASTS = MINUTE;
constexpr uint32_t STAYS_UP = 30 * MINUTE;   // past bedtime, for a snack
constexpr int DUSK_MINUTES = 30;             // how long before quiet hours the pet gets sleepy
constexpr int POKES = 5, CHEEKY_POKES = 8;   // this many within POKE_WINDOW are too many
constexpr uint32_t TICKLES = 10 * SECOND, CHEEKY_TICKLES = 20 * SECOND;   // and so is this much tickling
constexpr uint32_t POKE_WINDOW = 3 * SECOND;
constexpr int SHORT_PETTING = 150, LONG_PETTING = 500, LOVING_PETTING = 1500, CUDDLY_PETTING = 800;   // pixels
constexpr int LATE_EVENING = 21 * 60;

}  // namespace

const char* moodName(Mood m) {
  static const char* const NAMES[MOODS] = {"content", "happy", "excited", "playful", "mischievous", "curious", "focused", "proud", "loving",
                                           "sleepy", "asleep", "daydreaming", "wistful", "grumpy", "worried", "startled", "unwell"};
  return NAMES[(int)m];
}

bool isQuiet(const World& w) {
  if (w.clock < 0 || w.quietFrom == w.quietTo) return false;
  if (w.quietFrom < w.quietTo) return w.clock >= w.quietFrom && w.clock < w.quietTo;
  return w.clock >= w.quietFrom || w.clock < w.quietTo;
}

Phase MoodEngine::phaseOf(const World& w) {
  bool dark = w.darkness >= (dark_ ? 60 : 75);   // two levels, so a flickering lamp can't toggle it
  if (dark != dark_) {
    dark_ = dark;
    lightChanged_ = w.now;
  }
  if (w.clock >= 0) {
    if (isQuiet(w)) return Phase::Night;
    bool soon = w.quietFrom != w.quietTo && (w.quietFrom - w.clock + 1440) % 1440 <= DUSK_MINUTES;
    return soon ? Phase::Dusk : Phase::Day;
  }
  // Without a clock, a room that stays dark is night.
  uint32_t steady = w.now - lightChanged_;
  if (!dark_) return steady >= MINUTE ? Phase::Day : phase_;
  if (steady >= 10 * MINUTE) return Phase::Night;
  return steady >= 5 * MINUTE && phase_ == Phase::Day ? Phase::Dusk : phase_;
}

void MoodEngine::update(const World& w) {
  phase_ = phaseOf(w);
  clock_ = w.clock;
  toBedtime_ = phase_ == Phase::Dusk && w.clock >= 0 ? (w.quietFrom - w.clock + 1440) % 1440 : 0;
  if (phase_ == Phase::Day) tuckedIn_ = snacked_ = false;
  if (reacting_ && (int32_t)(w.now - ends_) >= 0) reacting_ = false;
  if (!reacting_) settle(w.now);
}

void MoodEngine::poke(uint32_t now) {
  if (mood_ == Mood::Startled) return;
  if (mood_ == Mood::Grumpy && feltFor(now) >= TURNS_AWAY) {   // from behind
    pokes_ = 0;
    return feel(Mood::Startled, now, STARTLED_LASTS);
  }
  if (pokes_ == 0 || now - firstPoke_ > POKE_WINDOW) {
    pokes_ = 0;
    firstPoke_ = now;
  }
  if (++pokes_ < (nature_ == Nature::Cheeky ? CHEEKY_POKES : POKES)) return;
  pokes_ = 0;
  feel(Mood::Grumpy, now, mood_ == Mood::Asleep ? WOKEN_LASTS : GRUMPY_LASTS);
}

void MoodEngine::tickle(uint32_t now) {
  if (!open()) return;
  if (!tickled(now)) tickledSince_ = now;
  lastTickle_ = now | 1;
  if (now - tickledSince_ < (nature_ == Nature::Cheeky ? CHEEKY_TICKLES : TICKLES)) return feel(Mood::Happy, now, GOOD_LASTS);
  lastTickle_ = 0;
  feel(Mood::Grumpy, now, WOKEN_LASTS);
}

void MoodEngine::petted(uint32_t now, int travelled) {
  switch (mood_) {
    case Mood::Asleep:
    case Mood::Startled:
    case Mood::Focused:
    case Mood::Unwell:
      break;
    case Mood::Grumpy:   // forgiven
      if (travelled >= LONG_PETTING) forgive(now);
      break;
    case Mood::Sleepy:   // tucked in
      if (travelled < LONG_PETTING) break;
      tuckedIn_ = true;
      settle(now);
      break;
    default:
      if (travelled >= (nature_ == Nature::Cuddly ? CUDDLY_PETTING : LOVING_PETTING)) feel(Mood::Loving, now, GOOD_LASTS);
      else if (travelled >= SHORT_PETTING && mood_ != Mood::Loving) feel(Mood::Happy, now, GOOD_LASTS);
  }
}

void MoodEngine::forgive(uint32_t now) {
  if (phase_ == Phase::Night) return calm(now);   // back to sleep
  feel(Mood::Happy, now, GOOD_LASTS);
}

bool MoodEngine::snack(uint32_t now) {
  if (mood_ == Mood::Grumpy) return forgive(now), true;
  if (mood_ != Mood::Sleepy || snacked_) return false;
  snacked_ = true;
  perkyUntil_ = now + STAYS_UP;
  bedtime_ = now + toBedtime_ * MINUTE + STAYS_UP;
  feel(Mood::Happy, now, GOOD_LASTS);
  return true;
}

void MoodEngine::hold(uint32_t now) {   // coaxes a startled pet back
  if (mood_ == Mood::Startled) calm(now);
}

void MoodEngine::calm(uint32_t now) {
  reacting_ = false;
  settle(now);
}

bool MoodEngine::open() const {
  switch (mood_) {
    case Mood::Asleep:
    case Mood::Sleepy:
    case Mood::Grumpy:
    case Mood::Startled:
    case Mood::Focused:
    case Mood::Unwell:
      return false;
    default:
      return true;
  }
}

void MoodEngine::praise(uint32_t now) {
  if (open()) feel(Mood::Happy, now, GOOD_LASTS);
}

void MoodEngine::achieve(uint32_t now) {
  if (open()) feel(Mood::Proud, now, GOOD_LASTS);
}

void MoodEngine::welcome(uint32_t now) {
  if (open()) feel(Mood::Excited, now, GOOD_LASTS);
}

void MoodEngine::wake(uint32_t now) {
  tuckedIn_ = false;
  feel(Mood::Happy, now, 10 * MINUTE);
}

void MoodEngine::beginFocus(uint32_t now) {
  focusing_ = true;
  tuckedIn_ = false;
  calm(now);
}

void MoodEngine::endFocus(uint32_t now, bool finished) {
  focusing_ = false;
  if (finished) feel(Mood::Proud, now, GOOD_LASTS);
  else calm(now);
}

void MoodEngine::feel(Mood m, uint32_t now, uint32_t lasts) {
  reacting_ = true;
  ends_ = now + lasts;
  become(m, now);
}

void MoodEngine::settle(uint32_t now) {
  uint32_t alone = now - lastTouch_;
  if (focusing_) return become(Mood::Focused, now);   // stays up with you, whatever the hour
  const bool perky = snacked_ && (int32_t)(perkyUntil_ - now) > 0, up = snacked_ && (int32_t)(bedtime_ - now) > 0;
  if ((phase_ == Phase::Night && !up) || tuckedIn_) return become(Mood::Asleep, now);
  if (mischief_ && !unwell_) return become(Mood::Mischievous, now);
  if (phase_ != Phase::Day && !perky) return become(Mood::Sleepy, now);
  if (unwell_) return become(Mood::Unwell, now);
  if (playing_) return become(Mood::Playful, now);
  if (clock_ >= LATE_EVENING && alone >= HOUR) return become(Mood::Wistful, now);
  // After 2 hours alone, every other half hour goes to daydreams.
  bool dreaming = alone >= 2 * HOUR && alone / (30 * MINUTE) % 2 == 0;
  become(dreaming ? Mood::Daydreaming : Mood::Content, now);
}

void MoodEngine::become(Mood m, uint32_t now) {
  if (m == mood_) return;
  if (mood_ == Mood::Asleep) lastTouch_ = now;   // the night doesn't count as time alone
  mood_ = m;
  since_ = now;
}
