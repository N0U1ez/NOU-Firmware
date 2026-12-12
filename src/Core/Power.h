// Battery readout through the BQ27220 fuel gauge (I2C 0x55).
// Register map: TI BQ27220 TRM (SLUUBD4A) - Voltage 0x08, StateOfCharge 0x2C, 16-bit little endian.
#pragma once
#include <stdint.h>

class Power {
 public:
  // Probes the gauge. Returns false when nothing ACKs at 0x55 (then percent() stays -1).
  bool begin();
  // Polls every few seconds. Returns true when a displayed value changed.
  bool update(uint32_t nowMs);

  bool gaugePresent() const { return present_; }
  int percent() const { return percent_; }       // 0..100, or -1 if unknown
  int millivolts() const { return millivolts_; } // or -1 if unknown

 private:
  bool poll();
  bool present_ = false;
  int percent_ = -1;
  int millivolts_ = -1;
  uint32_t lastPoll_ = 0;
};
