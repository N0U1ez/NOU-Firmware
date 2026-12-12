#pragma once
#include <stdint.h>
#include "Arduino.h"
#define MSBFIRST 1
#define SPI_MODE0 0
struct SPISettings { SPISettings(uint32_t = 0, uint8_t = 0, uint8_t = 0) {} };
namespace hostsim { inline bool cc1101Present = true; }
class SPIClass {
 public:
  void begin(int = -1, int = -1, int = -1, int = -1) {}
  void beginTransaction(SPISettings) { first_ = true; }
  void endTransaction() {}
  uint8_t transfer(uint8_t v) {
    if (first_) { first_ = false; cmd_ = v; return 0; }
    if (!hostsim::cc1101Present) return 0;
    switch (cmd_ & 0x3F) {  // CC1101 status registers
      case 0x30: return 0x00;   // PARTNUM
      case 0x31: return 0x14;   // VERSION
      case 0x34: return (uint8_t)(18 + ((hostsim::now / 40) % 23) + (((hostsim::now / 700) % 5) == 0 ? 30 : 0));  // RSSI
      case 0x35: return 0x0D;   // MARCSTATE: RX
      default: return 0;
    }
  }
 private:
  bool first_ = true;
  uint8_t cmd_ = 0;
};
