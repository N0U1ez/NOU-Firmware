#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "Arduino.h"
#include "IRremoteESP8266.h"
struct decode_results {
  decode_type_t decode_type = UNKNOWN;
  uint64_t value = 0;
  uint32_t address = 0, command = 0;
  uint16_t bits = 0, rawlen = 0;
  bool repeat = false, overflow = false;
  std::vector<uint16_t> raw;
};
inline String typeToString(decode_type_t t, bool = false) {
  static const char* const n[] = {"UNUSED", "RC5", "RC6", "NEC", "SONY", "PANASONIC", "JVC", "SAMSUNG", "LG", "SHARP", "KASEIKYO"};
  return String(t < 0 ? "UNKNOWN" : n[t]);
}
inline uint16_t getCorrectedRawLength(const decode_results* r) { return (uint16_t)r->raw.size(); }
inline uint16_t* resultToRawArray(const decode_results* r) {
  uint16_t* a = new uint16_t[r->raw.size() ? r->raw.size() : 1];
  for (size_t i = 0; i < r->raw.size(); i++) a[i] = r->raw[i];
  return a;
}
