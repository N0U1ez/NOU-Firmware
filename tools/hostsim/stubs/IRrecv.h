#pragma once
#include <deque>
#include "IRutils.h"
namespace hostsim { inline std::deque<decode_results> irQueue; inline int irSent = 0; }
class IRrecv {
 public:
  IRrecv(uint16_t, uint16_t = 100, uint8_t = 15, bool = false) {}
  void setUnknownThreshold(uint16_t) {}
  void enableIRIn() { on_ = true; }
  void disableIRIn() { on_ = false; }
  bool decode(decode_results* r) { if (!on_ || hostsim::irQueue.empty()) return false; *r = hostsim::irQueue.front(); hostsim::irQueue.pop_front(); return true; }
  void resume() {}
 private:
  bool on_ = false;
};
