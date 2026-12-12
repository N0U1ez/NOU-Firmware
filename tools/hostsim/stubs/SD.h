#pragma once
#include "FS.h"
#include "SPI.h"
#define CARD_NONE 0
#define CARD_SD 2
class SDFS : public fs::FS {
 public:
  SDFS() : FS(&hostsim::rootSd) {}
  bool begin(uint8_t, SPIClass&, uint32_t = 4000000, const char* = "/sd", uint8_t = 5, bool = false) {
    if (!hostsim::sdPresent) return false;
    std::filesystem::create_directories(hostsim::rootSd); on_ = true; return true;
  }
  void end() { on_ = false; }
  uint8_t cardType() { return on_ ? CARD_SD : CARD_NONE; }
  uint64_t totalBytes() { return 15931539456ULL; }
  uint64_t usedBytes() { return 2412000000ULL; }
 private:
  bool on_ = false;
};
inline SDFS SD;
