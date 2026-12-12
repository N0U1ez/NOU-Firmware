// Speaker beeps through the I2S amplifier. The driver is only installed while sound is enabled.
// CAUTION: the LILYGO wiki lists GPIO40 as both the amplifier's LRCLK and the LCD reset line;
// if the display flickers while sound is on, turn sound off (see docs/TROUBLESHOOTING.md).
#pragma once
#include <stdint.h>

struct SettingsData;

namespace Sound {
void apply(const SettingsData& s);        // installs / removes the driver, sets volume
void beep(uint16_t freqHz, uint16_t ms);  // blocking, <= 400 ms; no-op while disabled
void click();                             // key click if enabled in settings
void alarm();                             // three quick beeps
void end();                               // release the I2S peripheral
bool enabled();
}  // namespace Sound
