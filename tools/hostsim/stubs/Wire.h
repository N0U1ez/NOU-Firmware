#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hostsim { inline bool gaugePresent = true; inline uint8_t lastReg = 0; }

class TwoWire {
 public:
  bool begin(int, int, uint32_t = 0) { return true; }
  void beginTransmission(uint8_t addr) { addr_ = addr; }
  size_t write(uint8_t b) { hostsim::lastReg = b; return 1; }
  uint8_t endTransmission(bool = true) { return (addr_ == 0x55 && hostsim::gaugePresent) ? 0 : 2; }
  uint8_t requestFrom(int, int n) { idx_ = 0; return (uint8_t)n; }
  int read() {
    uint16_t v = hostsim::lastReg == 0x2C ? 76 : (hostsim::lastReg == 0x08 ? 3871 : 0);
    return idx_++ == 0 ? (v & 0xFF) : (v >> 8);
  }
 private:
  uint8_t addr_ = 0;
  int idx_ = 0;
};
inline TwoWire Wire;
