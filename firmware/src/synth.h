// Turns short lists of notes into sound, so there are no recordings to store. The
// board and the simulator both use it.
#pragma once
#include <math.h>
#include <stdint.h>

struct Note {
  enum Kind : uint8_t { Rest, Voice, Struck, Noise };   // struck notes die away like a knock
  Kind kind;
  uint16_t from, to;   // pitch in hertz, sliding from one to the other; for noise, how bright it is
  uint16_t ms;
  uint8_t loud;        // 0 to 100
  uint8_t warble;      // how far the pitch wavers, in percent
};

class Synth {
 public:
  enum { RATE = 22050 };   // samples a second

  Synth() {
    for (int i = 0; i <= 256; i++) sine_[i] = sinf(i * 6.2832f / 256);
  }

  // Replaces whatever is playing. Loudness never jumps, so there is no click.
  void start(const Note* notes, int count) {
    note_ = notes;
    count_ = count;
    at_ = 0;
  }

  bool busy() const { return count_ > 0 || level_ > 0.0005f; }

  float next() {   // the next sample, from -1 to 1
    if (at_ % 16 == 0) steer();
    if (count_ > 0 && ++at_ >= (uint32_t)note_->ms * RATE / 1000) {
      note_++;
      count_--;
      at_ = 0;
    }
    level_ += (target_ - level_) * 0.02f;
    noisy_ += ((hiss_ ? 1 : 0) - noisy_) * 0.02f;
    phase_ += step_;
    // A little second and third harmonic lets a tiny speaker suggest low notes.
    float tone = (wave(phase_) + 0.3f * wave(phase_ * 2) + 0.12f * wave(phase_ * 3)) * 0.75f;
    seed_ = seed_ * 1664525 + 1013904223;
    soft_ += ((int32_t)seed_ / 2147483648.0f - soft_) * bright_;
    float out = level_ * (tone * (1 - noisy_) + soft_ * noisy_ * 1.2f);
    return out > 1 ? 1 : out < -1 ? -1 : out;
  }

 private:
  const Note* note_ = nullptr;
  int count_ = 0;
  uint32_t at_ = 0, phase_ = 0, step_ = 0, seed_ = 1;
  float level_ = 0, target_ = 0, noisy_ = 0, soft_ = 0, bright_ = 0.5f;
  bool hiss_ = false;
  float sine_[257];

  float wave(uint32_t phase) const {
    int i = phase >> 24;
    float part = (phase & 0xFFFFFF) / 16777216.0f;
    return sine_[i] + (sine_[i + 1] - sine_[i]) * part;
  }

  void steer() {   // pitch and loudness, a few times each millisecond
    if (count_ <= 0 || note_->kind == Note::Rest) {
      target_ = 0;
      return;
    }
    const Note& n = *note_;
    float t = at_ * 1000.0f / RATE / n.ms;
    float hz = n.from + ((float)n.to - n.from) * t;
    hz *= 1 + n.warble * 0.01f * sinf(at_ * (6.2832f * 7 / RATE));
    hiss_ = n.kind == Note::Noise;
    if (hiss_) bright_ = 1 - expf(-6.2832f * hz / RATE);
    else step_ = hz * (4294967296.0f / RATE);
    float shape = n.kind == Note::Struck ? expf(-5 * t) : t < 0.15f ? t / 0.15f : t > 0.6f ? (1 - t) / 0.4f : 1;
    target_ = n.loud * 0.01f * shape;
  }
};

// Turns samples into the chip's 8-bit steps. Quiet sounds use only a few of them, which
// alone would sound rough, so this makes four steps for each sample and pushes the
// rounding errors up to pitches nobody can hear.
class Stepper {
 public:
  enum { STEPS = 4 };

  void push(float sample, uint8_t* steps) {   // sample is from 0 to 255
    bool still = sample == last_ && sample == floorf(sample);
    for (int i = 1; i <= STEPS; i++) {
      float wanted = last_ + (sample - last_) * i / STEPS + (still ? 0 : 2 * e1_ - e2_);
      int whole = (int)floorf(wanted + 0.5f);
      e2_ = still ? 0 : e1_;
      e1_ = still ? 0 : wanted - whole;
      steps[i - 1] = whole < 0 ? 0 : whole > 255 ? 255 : whole;
    }
    last_ = sample;
  }

 private:
  float last_ = 0, e1_ = 0, e2_ = 0;
};

// How far the speaker moves at a volume from 0 to 100. Even at 100 it stays within
// what a 1 watt speaker can take, and low settings stay soft.
inline float gainOf(int volume) { return volume <= 0 ? 0 : 0.6f * powf(volume / 100.0f, 1.5f); }

// Everything between a list of notes and the speaker's pin. The pin can't go below
// ground, so while there is sound it rests a little above it. The higher it rests, the
// more of the power supply's noise comes through, so it rests only as high as the
// volume needs, and goes back to ground soon after.
class Voice {
 public:
  enum { FULL = 127, MARGIN = 10 };

  static int restFor(int volume) { return (int)ceilf(gainOf(volume) * FULL * PEAK) + MARGIN; }

  void start(const Note* notes, int count, int volume) {
    synth_.start(notes, count);
    wanted_ = gainOf(volume) * FULL;
    rest_ = restFor(volume);
    idle_ = 0;
  }

  bool ready() const { return level_ >= rest_ - 1; }          // high enough for the sound to begin
  bool busy() const { return idle_ < LINGER || level_ > 0; }  // false once back at ground

  void next(uint8_t* steps) {   // the next Stepper::STEPS steps
    // The level glides, so the speaker doesn't pop.
    float goal = idle_ < LINGER ? rest_ : 0;
    glide_ += (goal - glide_) * GLIDE;
    level_ += (glide_ - level_) * GLIDE;
    if (fabsf(goal - level_) < 0.02f && fabsf(goal - glide_) < 0.02f) level_ = glide_ = goal;
    float room = (level_ - MARGIN / 2) / PEAK;
    gain_ += (wanted_ - gain_) * 0.01f;
    float sound = 0;
    if (synth_.busy() && (ready() || begun_)) {
      begun_ = true;
      idle_ = 0;
      sound = synth_.next() * (gain_ < room ? gain_ : room > 0 ? room : 0);
    } else if (!synth_.busy()) {
      begun_ = false;
      if (idle_ < LINGER) idle_++;
    }
    stepper_.push(level_ + sound, steps);
  }

 private:
  static constexpr int LINGER = Synth::RATE / 12;
  static constexpr float GLIDE = 1 / (Synth::RATE * 0.005f), PEAK = 0.7f;   // no sound is louder than this
  Synth synth_;
  Stepper stepper_;
  float wanted_ = 0, gain_ = 0, glide_ = 0, level_ = 0;
  int rest_ = 0, idle_ = LINGER;
  bool begun_ = false;
};
