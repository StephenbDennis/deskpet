// The touchpad, the media keys and the shortcut buttons. It stays open while it is used,
// unlike other pages, so it also keeps reminders and the web page going.
#include "control.h"
#include "helper.h"
#include "trackpad.h"
#include "ui.h"

namespace pet {
namespace {

constexpr uint32_t PATIENCE = 3 * MINUTE;
constexpr uint32_t PRESSED = 0xFFD58A, PAD = 0xEEDFC6, REST = 0xE3CFB0;
constexpr int TOP = 46, PAD_BOTTOM = 266, STRIP = 200, PLAY_TOP = 206;
const int TAB_ENDS[] = {76, 122, 200, 240};
constexpr uint8_t SHIFT = 2, WIN = 8;                      // modifier keys
constexpr uint16_t NEXT = 0xB5, PREVIOUS = 0xB6, PLAY = 0xCD, MUTE = 0xE2, LOUDER = 0xE9, SOFTER = 0xEA;

struct Key {
  int16_t x, y, w, h;
  const char* label;
  uint16_t media;            // a media key, or
  uint8_t modifiers, code;   // a key for Windows, by its place on the keyboard
};
const Key MEDIA_KEYS[] = {
    {8, 52, 70, 70, "Previous", PREVIOUS, 0, 0}, {85, 52, 70, 70, "Play or pause", PLAY, 0, 0}, {162, 52, 70, 70, "Next", NEXT, 0, 0},
    {8, 130, 108, 66, "Volume -", SOFTER, 0, 0}, {124, 130, 108, 66, "Volume +", LOUDER, 0, 0}, {8, 204, 224, 60, "Mute", MUTE, 0, 0},
};
const Key SHORTCUTS[] = {
    {8, 48, 108, 49, "Lock", 0, WIN, 0x0F},        {124, 48, 108, 49, "Show desktop", 0, WIN, 0x07},
    {8, 104, 108, 49, "Screenshot", 0, WIN, 0x46}, {124, 104, 108, 49, "Mute", MUTE, 0, 0},
    {8, 160, 108, 49, "Taskbar 1", 0, WIN, 0x1E},  {124, 160, 108, 49, "Taskbar 2", 0, WIN, 0x1F},
    {8, 216, 108, 49, "Taskbar 3", 0, WIN, 0x20},  {124, 216, 108, 49, "Taskbar 4", 0, WIN, 0x21},
};

const Key* keysOf(Tab tab, int& count) {
  count = tab == Tab::Media ? 6 : tab == Tab::Shortcuts ? 8 : 0;
  return tab == Tab::Media ? MEDIA_KEYS : SHORTCUTS;
}

void drawKey(const Key& k, bool pressed) {
  uint32_t paper = pressed ? PRESSED : BUTTON;
  const int x = k.x + k.w / 2, y = k.y + k.h / 2;
  bool picture = k.media == PLAY || k.media == NEXT || k.media == PREVIOUS;
  g().fillRoundRect(k.x, k.y, k.w, k.h, 7, paper);
  if (!picture) {
    g().setFont(&fonts::DejaVu12);
    g().setTextDatum(textdatum_t::middle_center);
    g().setTextColor(INK);
    g().drawString(k.label, x, y);
  } else if (k.media == PLAY) {
    g().fillTriangle(x - 18, y - 13, x - 18, y + 13, x + 3, y, INK);
    g().fillRect(x + 8, y - 13, 5, 27, INK);
    g().fillRect(x + 17, y - 13, 5, 27, INK);
  } else {
    int way = k.media == NEXT ? 1 : -1;
    for (int i = -1; i < 1; i++) g().fillTriangle(x + way * i * 15, y - 12, x + way * i * 15, y + 12, x + way * (i * 15 + 15), y, INK);
    g().fillRect(way > 0 ? x + 15 : x - 19, y - 12, 4, 25, INK);
  }
}

void words(const char* text, int x, int y, uint32_t colour) {
  g().setFont(&fonts::DejaVu12);
  g().setTextDatum(textdatum_t::middle_center);
  g().setTextColor(colour);
  g().drawString(text, x, y);
}

void drawPage(Tab tab, bool connected) {
  static const char* const NAMES[] = {"Touchpad", "Media", "Shortcuts", "Play"};
  g().fillScreen(PAPER);
  tabs(NAMES, TAB_ENDS, 4, (int)tab);
  if (!connected) {
    words("No computer is connected.", 120, 92, INK);
    words("Is yours awake, with its", 120, 124, SOFT);
    words("Bluetooth switched on?", 120, 142, SOFT);
    words("To pair a new one, open", 120, 178, SOFT);
    words("Settings in Windows, then", 120, 196, SOFT);
    words("Bluetooth & devices, then", 120, 214, SOFT);
    words("Add device.", 120, 232, SOFT);
    return button(12, BUTTONS, 216, 36, "Done");
  }
  if (tab == Tab::Touchpad) {
    g().fillRoundRect(8, TOP, 224, PAD_BOTTOM - TOP, 9, PAD);
    g().fillRect(STRIP, TOP + 12, 2, PAD_BOTTOM - TOP - 24, REST);
    g().fillTriangle(216, TOP + 16, 209, TOP + 28, 223, TOP + 28, SOFT);
    g().fillTriangle(216, PAD_BOTTOM - 17, 209, PAD_BOTTOM - 29, 223, PAD_BOTTOM - 29, SOFT);
    words("Slide to move", 104, 138, SOFT);
    words("Tap to click", 104, 156, SOFT);
    words("Tap, then slide, to drag", 104, 174, SOFT);
    return twoButtons("Right click", "Done");
  }
  if (tab == Tab::Play) {
    words("Play time", 120, 66, INK);
    line("For 10 minutes, your cursor", 96);
    line("gets a tug now and then.", 113);
    line("Never a click or a key press.", 130);
    line("Tap me within 10 seconds", 158);
    line("to win, or later to stop.", 175);
    if (play.on()) button(12, PLAY_TOP, 216, 44, "Stop");
    else if (canPlay()) button(12, PLAY_TOP, 216, 44, "Start");
    else words(isAsleep() ? named(" is asleep now.", "Asleep now.").c_str() : "Not during a focus session.", 120, PLAY_TOP + 22, INK);
  }
  int count;
  const Key* keys = keysOf(tab, count);
  for (int i = 0; i < count; i++) drawKey(keys[i], false);
  button(12, BUTTONS, 216, 36, "Done");
}

void press(const Key& k) {
  if (k.media) control.media(k.media);
  else control.key(k.modifiers, k.code);
}

}  // namespace

void showControls(Tab tab) {
  Trackpad pad(STRIP);
  const Key* held = nullptr;
  uint32_t used = board::now(), repeatAt = 0;
  bool connected = control.ready();
  control.begin();
  drawPage(tab, connected);
  for (;;) {
    board::wait(10);
    finger.poll();
    boot.poll();
    const uint32_t now = board::now();
    world.now = now;
    world.clock = clockMinutes();
    answerPages();
    if (finger.down) used = now;
    if (boot.pressed) {
      control.stop();
      stopPlay();
      hush();
      board::log("control stopped");
      break;
    }
    bool resting = !finger.down && !finger.released && now - used >= 1500;
    if (board::link().passkey || now - used >= PATIENCE || (resting && cardWaiting())) break;
    board::backlight(pageLight());
    Colour c = silenced ? Colour{0, 0, 0} : controlColour(world, mood, settings);
    board::led(c.r, c.g, c.b);

    if (control.ready() != connected || !control.active()) {   // came or went, and nothing is held down any more
      control.stop();
      connected = control.ready();
      control.begin();
      pad.reset();
      held = nullptr;
      drawPage(tab, connected);
    }
    if (finger.pressed && finger.at.y < 40) {
      int i = 0;
      while (i < 3 && finger.at.x >= TAB_ENDS[i]) i++;
      Tab wanted = (Tab)i;
      if (wanted == tab) continue;
      tab = wanted;
      pad.reset();
      drawPage(tab, connected);
      continue;
    }
    if (finger.pressed && finger.at.y >= BUTTONS - 4) {
      pad.reset();
      if (tab != Tab::Touchpad || !connected || finger.at.x >= 120) break;
      control.click(true);
      continue;
    }
    if (!connected) continue;
    if (tab == Tab::Play) {
      if (!finger.pressed || finger.at.y < PLAY_TOP - 4 || finger.at.y > PLAY_TOP + 50) continue;
      control.stop();
      if (play.on()) stopPlay();
      else if (canPlay()) startPlay();
      else continue;
      break;
    }
    if (tab == Tab::Touchpad) {
      if (finger.pressed && finger.at.y < TOP - 2) continue;
      Trackpad::Moves m = pad.follow(finger, now);
      if (m.grab) control.holdLeft(true);
      control.move(m.dx, m.dy);
      control.scroll(m.notches);
      control.flush();
      if (m.drop) control.holdLeft(false);
      if (m.click) control.click();
      continue;
    }
    if (finger.pressed) {
      int count;
      const Key* keys = keysOf(tab, count);
      for (int i = 0; i < count; i++) {
        const Key& k = keys[i];
        if (finger.at.x < k.x || finger.at.x >= k.x + k.w || finger.at.y < k.y || finger.at.y >= k.y + k.h) continue;
        held = &k;
        drawKey(k, true);
        press(k);
        repeatAt = now + 500;
      }
    } else if (held && !finger.down) {
      drawKey(*held, false);
      held = nullptr;
    } else if (held && (held->media == LOUDER || held->media == SOFTER) && reached(now, repeatAt)) {   // holding keeps going
      press(*held);
      repeatAt = now + 150;
    }
  }
  control.stop();
}

}  // namespace pet
