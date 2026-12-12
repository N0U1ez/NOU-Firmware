// Vector icons drawn from primitives (no bitmap assets, any size, any colour).
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

enum class Icon : uint8_t {
  Wireless,
  SubGhz,
  Nfc,
  Infrared,
  Apps,
  Games,
  Files,
  Settings,
  About,
  Store,
  Power,
  Chevron,  // small UI glyphs
  Check,
  Back,
};

namespace Icons {
// Draws icon `id` centred on (cx, cy) inside a size x size box.
//   fg / fg2 : primary and secondary colour,  cut : colour of cut-outs (the surface behind)
void draw(TFT_eSPI& g, Icon id, int cx, int cy, int size, uint16_t fg, uint16_t fg2, uint16_t cut);
}  // namespace Icons
