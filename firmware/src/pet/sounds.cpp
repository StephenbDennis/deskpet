#include "sounds.h"

#include "../board.h"

namespace pet {
namespace {

constexpr uint32_t NEARBY = 10000;   // someone who touched the pet this recently is still there
constexpr uint32_t TURN = 300;       // the first of several sounds at once wins
uint32_t lastSaid = 0;

constexpr Note::Kind REST = Note::Rest, VOICE = Note::Voice, STRUCK = Note::Struck, NOISE = Note::Noise;

// Pitches stay above 500 Hz, because a small speaker can hardly play lower ones.
const Note CHIRP[] = {{VOICE, 1500, 2100, 80, 65, 0}, {REST, 0, 0, 30, 0, 0}, {VOICE, 1700, 2500, 100, 75, 0}};
const Note COO[] = {{VOICE, 980, 1120, 160, 45, 2}, {VOICE, 1120, 900, 460, 55, 3}};
const Note GIGGLE[] = {{VOICE, 1900, 1700, 60, 55, 0}, {REST, 0, 0, 40, 0, 0}, {VOICE, 2100, 1850, 60, 65, 0}, {REST, 0, 0, 40, 0, 0},
                       {VOICE, 1950, 1700, 60, 60, 0}, {REST, 0, 0, 40, 0, 0}, {VOICE, 2150, 1800, 80, 55, 0}};
const Note HMPH[] = {{NOISE, 1800, 1200, 60, 30, 0}, {VOICE, 780, 540, 200, 65, 5}};
const Note SQUEAK[] = {{VOICE, 1400, 2900, 110, 75, 0}, {VOICE, 2900, 2500, 70, 50, 0}};
const Note CRUNCH[] = {{NOISE, 5200, 4200, 50, 60, 0}, {REST, 0, 0, 60, 0, 0}, {NOISE, 4600, 3600, 50, 50, 0}, {REST, 0, 0, 70, 0, 0}, {NOISE, 3800, 3000, 50, 40, 0}};
const Note BOOP[] = {{VOICE, 1100, 1300, 70, 45, 0}};
const Note CATCH[] = {{VOICE, 1300, 1300, 70, 60, 0}, {VOICE, 1950, 1950, 130, 70, 0}};
const Note WHOOSH[] = {{NOISE, 900, 4200, 180, 40, 0}, {NOISE, 4200, 1000, 160, 35, 0}};
const Note JUGGLE[] = {{VOICE, 1200, 1300, 80, 45, 0}, {REST, 0, 0, 140, 0, 0}, {VOICE, 1500, 1600, 80, 45, 0}, {REST, 0, 0, 140, 0, 0},
                       {VOICE, 1800, 1900, 80, 45, 0}, {REST, 0, 0, 140, 0, 0}, {VOICE, 1500, 1600, 80, 45, 0}, {REST, 0, 0, 140, 0, 0}, {VOICE, 1800, 2000, 140, 55, 0}};
const Note POOF[] = {{NOISE, 4500, 700, 340, 60, 0}};
const Note WHEE[] = {{VOICE, 1000, 2300, 420, 55, 1}};
const Note LAND[] = {{STRUCK, 700, 520, 130, 75, 0}};
const Note WOBBLE[] = {{VOICE, 1500, 1050, 1100, 45, 12}};
const Note PEEKABOO[] = {{VOICE, 1200, 1200, 120, 55, 0}, {REST, 0, 0, 60, 0, 0}, {VOICE, 1700, 2300, 180, 70, 0}};
const Note WONDER[] = {{VOICE, 1100, 1000, 100, 45, 0}, {VOICE, 1000, 1650, 220, 55, 0}};
const Note TADA[] = {{VOICE, 1320, 1320, 100, 55, 0}, {REST, 0, 0, 20, 0, 0}, {VOICE, 1320, 1320, 70, 50, 0}, {VOICE, 1760, 1760, 300, 65, 1}};
const Note GOODNIGHT[] = {{VOICE, 1100, 900, 280, 40, 1}, {REST, 0, 0, 80, 0, 0}, {VOICE, 900, 720, 480, 35, 1}};
const Note TIMER[] = {{VOICE, 880, 840, 180, 60, 1}, {REST, 0, 0, 80, 0, 0}, {VOICE, 940, 800, 360, 70, 1}, {REST, 0, 0, 420, 0, 0},
                      {VOICE, 880, 840, 180, 60, 1}, {REST, 0, 0, 80, 0, 0}, {VOICE, 940, 800, 360, 70, 1}};
const Note KNOCK[] = {{STRUCK, 950, 650, 90, 90, 0}, {REST, 0, 0, 120, 0, 0}, {STRUCK, 950, 650, 90, 90, 0}, {REST, 0, 0, 120, 0, 0}, {STRUCK, 950, 650, 110, 95, 0}};
const Note BIRTHDAY[] = {{VOICE, 784, 784, 170, 50, 0}, {REST, 0, 0, 30, 0, 0}, {VOICE, 784, 784, 100, 45, 0}, {REST, 0, 0, 20, 0, 0}, {VOICE, 880, 880, 280, 60, 0}, {REST, 0, 0, 30, 0, 0},
                         {VOICE, 784, 784, 280, 55, 0}, {REST, 0, 0, 30, 0, 0}, {VOICE, 1047, 1047, 280, 65, 0}, {REST, 0, 0, 30, 0, 0}, {VOICE, 988, 988, 520, 60, 1}};

struct Entry {
  const char* name;
  const Note* notes;
  int count;
};

template <int N>
constexpr Entry entry(const char* name, const Note (&notes)[N]) { return {name, notes, N}; }

const Entry ENTRIES[SOUNDS] = {
    entry("chirp", CHIRP), entry("coo", COO), entry("giggle", GIGGLE), entry("hmph", HMPH), entry("squeak", SQUEAK),
    entry("crunch", CRUNCH), entry("boop", BOOP), entry("catch", CATCH), entry("whoosh", WHOOSH), entry("juggle", JUGGLE),
    entry("poof", POOF), entry("whee", WHEE), entry("land", LAND), entry("wobble", WOBBLE), entry("peekaboo", PEEKABOO),
    entry("wonder", WONDER), entry("tada", TADA), entry("goodnight", GOODNIGHT), entry("timer", TIMER), entry("knock", KNOCK),
    entry("birthday", BIRTHDAY),
};

bool hushed() { return settings.volume <= 0 || silenced || isQuiet(world) || (world.clock < 0 && mood.phase() == Phase::Night); }

void play(Sound s) {
  const Entry& e = ENTRIES[(int)s];
  lastSaid = world.now | 1;
  board::log("sound: %s", e.name);
  board::play(e.notes, e.count, settings.volume);
}

}  // namespace

const char* soundName(Sound s) { return ENTRIES[(int)s].name; }

const Note* notesOf(Sound s, int& count) {
  count = ENTRIES[(int)s].count;
  return ENTRIES[(int)s].notes;
}

void say(Sound s) {
  if (hushed() || !isWithin(NEARBY, lastFinger, world.now)) return;
  bool urgent = s == Sound::Hmph || s == Sound::Squeak;
  if (!urgent && isWithin(TURN, lastSaid, world.now)) return;
  play(s);
}

void announce(Sound s) {
  if (!hushed()) play(s);
}

void tryOut(Sound s) {
  if (settings.volume > 0) play(s);
}

void sayMood(Mood m) {
  switch (m) {
    case Mood::Happy: return say(Sound::Chirp);
    case Mood::Excited:
    case Mood::Playful: return say(Sound::Whee);
    case Mood::Curious: return say(Sound::Wonder);
    case Mood::Proud: return say(Sound::Tada);
    case Mood::Loving: return say(Sound::Coo);
    case Mood::Asleep: return say(Sound::Goodnight);
    case Mood::Grumpy: return say(Sound::Hmph);
    case Mood::Startled: return say(Sound::Squeak);
    default: return;
  }
}

}  // namespace pet
