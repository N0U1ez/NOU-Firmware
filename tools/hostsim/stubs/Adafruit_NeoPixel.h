#pragma once
#include <stdint.h>
#include <string.h>
#define NEO_GRB 0
#define NEO_KHZ800 0
namespace hostsim { inline uint32_t leds[8]; inline uint8_t ledBright = 255; inline int ledShows = 0; }
class Adafruit_NeoPixel {
 public:
  Adafruit_NeoPixel(uint16_t, int16_t, uint16_t) {}
  void begin() {}
  void clear() { memset(hostsim::leds, 0, sizeof hostsim::leds); }
  void show() { hostsim::ledShows++; }
  void setBrightness(uint8_t b) { hostsim::ledBright = b; }
  void setPixelColor(uint16_t i, uint32_t c) { if (i < 8) hostsim::leds[i] = c; }
  static uint32_t Color(uint8_t r, uint8_t g, uint8_t b) { return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b; }
};
