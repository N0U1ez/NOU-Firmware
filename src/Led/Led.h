// The 8 WS2812 LEDs on GPIO14. Brightness is capped (the strip shares the battery rail).
#pragma once
#include <stdint.h>

struct SettingsData;

namespace Leds {
void begin();                                                // allocate the driver (idempotent)
void apply(const SettingsData& s, uint16_t accent565);      // mode, colour, brightness
void tick(uint32_t nowMs);                                   // animations
void flash();                                                // short white blink on key press (if enabled)
void off();                                                  // all dark, animations stopped
}  // namespace Leds
