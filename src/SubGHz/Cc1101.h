// CC1101 sub-GHz transceiver, RECEIVE ONLY. This driver deliberately has no transmit path: it
// never writes the PA table, never enters TX and never strobes STX. Frequency registers assume
// the usual 26 MHz crystal (unverified on this board: check against a known signal).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Cc1101 {

bool begin();                  // reset and detect; idempotent. true when a CC1101 answered
void end();                    // idle, power down, release the interrupt
bool present();
uint8_t partNumber();
uint8_t version();

bool setFrequencyMHz(float mhz);   // false outside 300-348, 387-464 and 779-928 MHz
float frequencyMHz();
const char* pathName();            // which antenna path the RF switch selects
void startRx();
void idle();
int rssiDbm();                     // dBm, about -110 (noise) to -10 (very strong)
uint8_t marcState();
const char* marcName(uint8_t state);

// Asynchronous OOK pulse capture on GDO0. Open it only while a signal is present (the noise
// floor toggles the pin very fast); the caller gates it with rssiDbm().
void captureOpen();
void captureClose();
bool captureIsOpen();
size_t captureRead(uint16_t* out, size_t maxCount);   // alternating microsecond durations, glitches merged
bool captureOverflowed();                              // true once after the ring buffer filled up

}  // namespace Cc1101
