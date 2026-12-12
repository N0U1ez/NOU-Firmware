// Screen dimming / blanking, auto power-off, shutdown (deep sleep) and restart.
// Shutdown parks the peripheral rail low and sleeps until the side key (GPIO6) is pressed.
#pragma once
#include <stdint.h>

class Display;
class Settings;

namespace PowerMgr {

using Hook = void (*)();

void begin(Display* display, Settings* settings);
void addShutdownHook(Hook hook);   // called (in order) before sleep or restart

// Call every loop. lastInputMs = time of the last key event; keepAwake = something is running
// that must not be blanked or powered off (transfer, game, analyser...).
void tick(uint32_t nowMs, uint32_t lastInputMs, bool keepAwake);
bool screenOff();
void blankNow();   // screen off immediately; any key wakes it
// Call for every key. Returns true when the key only woke a blank screen and must be dropped.
bool wakeOnKey();

void shutdown();   // deep sleep; never returns
void restart();    // hooks, save settings, reboot

}  // namespace PowerMgr
