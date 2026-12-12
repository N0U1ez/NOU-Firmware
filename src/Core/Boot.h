// Crash-loop protection. The reset reason of every boot is inspected; two abnormal resets in a
// row (panic, watchdog, brown-out) start the next boot in SAFE MODE, which skips everything
// optional: SD auto-mount, LEDs, Wi-Fi auto-connect and Web UI auto-start.
#pragma once
#include <stdint.h>

namespace Boot {
void begin();                  // first thing after Serial; reads the reset reason
bool safeMode();               // true when this boot is a safe-mode boot
void requestSafeMode();        // e.g. knob held during start-up
bool recoveredFromCrash();     // previous run ended abnormally
const char* resetReasonText();
uint8_t crashCount();
void tick(uint32_t nowMs);     // after 10 s of stable running the crash counter is cleared
}  // namespace Boot
