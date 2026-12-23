// How the pet grows. Days together and small kindnesses add to a bond, which never
// drops and unlocks tricks, toys and outfits. How the pet is treated also shapes its
// nature, which slowly fades back to easygoing.
//
// A day counts whether or not anyone touched the pet, so being busy costs nothing.
#pragma once
#include <stdint.h>

#include <string>

// Times are kept as `now | 1`, so that 0 can mean never. That may be a millisecond
// ahead, so ask with this instead of subtracting.
inline bool isWithin(uint32_t lasts, uint32_t since, uint32_t now) { return since && now - since + 1 <= lasts; }

enum class Gift : uint8_t { Twirl, StarBall, Scarf, Somersault, Plane, Hat, Juggling, Vanishing, Crown };   // in the order they come
constexpr int GIFTS = 9;
const char* giftName(Gift g);
inline bool isToy(Gift g) { return g == Gift::StarBall || g == Gift::Plane; }
inline bool isOutfit(Gift g) { return g == Gift::Scarf || g == Gift::Hat || g == Gift::Crown; }   // the rest are tricks

// Shy comes from rough handling, never from being left alone.
enum class Nature : uint8_t { Easygoing, Cuddly, Cheeky, Shy };
const char* natureName(Nature n);

class Growth {
 public:
  static constexpr int A_DAY = 10, MOST_KINDNESS = 10;   // points for a day, and the most it can add
  static constexpr int MOST_TREATED = 12;                // so no single day decides the pet's nature

  // Both return true if something changed and needs saving.
  bool kindness(int points);
  bool treated(Nature n, int points);
  void newDay();

  int bond() const { return bond_; }
  int days() const { return days_; }
  int unlocked() const;                                  // how many gifts
  bool has(Gift g) const { return (int)g < unlocked(); }
  int daysToNext() const;                                // without a single touch, or 0 with everything unlocked
  Nature nature() const { return nature_; }

  int shown() const { return shown_; }                   // how many gifts the pet has shown off
  void showOff() { if (shown_ < unlocked()) shown_++; }

  std::string save() const;
  void load(const std::string& text);

 private:
  void judge();

  int bond_ = 0, days_ = 0, shown_ = 0, kindToday_ = 0;
  int score_[3] = {}, today_[3] = {};                    // cuddly, cheeky, shy: 0 to 100
  Nature nature_ = Nature::Easygoing;
};
