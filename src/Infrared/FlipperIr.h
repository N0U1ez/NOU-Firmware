// Reader for Flipper-compatible ".ir" remote files (text). Signals are listed from the file and
// sent on demand: parsed NEC / NECext / Samsung32 / SIRC codes and raw timing lists.
#pragma once
#include <stdint.h>

namespace FlipperIr {

struct Signal {
  char name[28];
  char protocol[12];   // "" for raw signals
  uint32_t address;
  uint32_t command;
  uint32_t freqHz;     // raw only
  uint16_t rawCount;   // raw only
  bool raw;
  bool sendable;
};

// Lists the signals of a file (at most `max`). Returns how many were found, -1 if unreadable.
int list(uint8_t vol, const char* path, Signal* out, int max);
// Sends the index-th signal of the file.
bool send(uint8_t vol, const char* path, int index);

}  // namespace FlipperIr
