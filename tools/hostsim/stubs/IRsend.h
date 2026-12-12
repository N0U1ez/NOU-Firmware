#pragma once
#include "IRrecv.h"
class IRsend {
 public:
  explicit IRsend(uint16_t) {}
  void begin() {}
  bool send(decode_type_t t, uint64_t, uint16_t, uint16_t = 0) { hostsim::irSent++; return t == NEC || t == SAMSUNG || t == SONY; }
  void sendRaw(const uint16_t*, uint16_t, uint16_t) { hostsim::irSent++; }
};
