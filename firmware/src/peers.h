// Who is connected over Bluetooth. News about a device can arrive in any order: a
// returning computer often passes the pairing check before it is said to have joined,
// and one that vanishes early may never be said to have left.
#pragma once
#include <stdint.h>

#include <string>

struct Peer {
  static constexpr uint16_t NOBODY = 0xFFFF;
  uint16_t handle = NOBODY;
  bool listens = false;        // to key presses, as only a computer does
  bool trusted = false;        // the pairing code was entered, now or earlier
  bool page = false, capsLock = false;
  uint32_t since = 0;
  std::string in, out;

  // The page opened or closed. The computer may stay connected as a mouse either way, so
  // this is the only sign of it. Half a message from the page before must not spoil the next.
  void pageListens(bool on) {
    in.clear();
    out.clear();
    if (!on) page = false;   // it is only a page once it has said hello
  }
};

class Peers {
 public:
  static constexpr int MOST = 3;

  Peer* find(uint16_t handle) {
    for (Peer& p : all_)
      if (handle != Peer::NOBODY && p.handle == handle) return &p;
    return nullptr;
  }

  // The device, noted down if it is new. Null only if the list is full.
  Peer* meet(uint16_t handle, uint32_t now) {
    if (Peer* p = find(handle)) return p;
    if (handle == Peer::NOBODY) return nullptr;
    for (Peer& p : all_) {
      if (p.handle != Peer::NOBODY) continue;
      p = Peer();
      p.handle = handle;
      p.since = now;
      return &p;
    }
    return nullptr;
  }

  void forget(uint16_t handle) {
    if (Peer* p = find(handle)) *p = Peer();
  }

  template <typename Connected>
  void forgetGone(Connected connected) {   // those who left without a word
    for (Peer& p : all_)
      if (p.handle != Peer::NOBODY && !connected(p.handle)) p = Peer();
  }

  // Where key presses go: to a device that has entered the code, and nowhere else. One
  // that is known to listen for them comes first, and then the one that connected last.
  const Peer* computer() const {
    const Peer* found = nullptr;
    for (const Peer& p : all_) {
      if (p.handle == Peer::NOBODY || !p.trusted) continue;
      if (!found || p.listens > found->listens || (p.listens == found->listens && p.since > found->since)) found = &p;
    }
    return found;
  }

  Peer* begin() { return all_; }
  Peer* end() { return all_ + MOST; }

 private:
  Peer all_[MOST];
};
