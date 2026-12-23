// Everything that covers the pet: the card for reminders and the timer, and pages that
// open on a tap and close themselves.
#pragma once
#include "state.h"

namespace pet {

// A due reminder changes the LED at once. After a minute, or at the next touch, the pet
// shows it on a card. A finished timer shows straight away. Call this on every pass;
// it returns true if a touch was for the card.
bool remind();
bool asking();           // a reminder, the timer or a finished focus session wants to be noticed
bool cardWaiting();      // whether a card should take over from a page that stays open
void remindersChanged();

bool showPets();         // who lives here; true if there is something to see, so the page behind it closes too
void showPasskey();
void showFault();        // what the pet has when unwell, and the medicine
void showTasks();
void showTimer();        // and focus sessions
void showReminders();    // what is planned, and a way to add more
void showNightLight();   // a full white screen

void markTask(int id, bool done);
uint8_t pageLight();

// The pet's remote control for the computer
enum class Tab : uint8_t { Touchpad, Media, Shortcuts };
void showControls(Tab tab);

}  // namespace pet
