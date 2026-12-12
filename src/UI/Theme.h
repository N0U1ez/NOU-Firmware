// Colour themes. Four built-in palettes plus an optional accent override.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Theme {

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

struct Palette {
  const char* name;
  uint16_t bg;        // screen background
  uint16_t panel;     // status bar, cards, dialogs
  uint16_t panelHi;   // selected row / pressed
  uint16_t line;      // separators, borders
  uint16_t text;      // primary text
  uint16_t textDim;   // secondary text
  uint16_t accent;    // primary accent (blue family)
  uint16_t accent2;   // secondary accent (cyan family)
  uint16_t onAccent;  // text drawn on top of the accent colour
  uint16_t ok;
  uint16_t warn;
  uint16_t err;
  uint8_t radius;     // corner radius of cards and rows (0 = sharp)
  bool glow;          // soft accent halo behind the selected card
};

constexpr uint8_t kThemeCount = 4;
constexpr uint8_t kAccentCount = 7;  // index 0 = "use the theme's own accent"

// Resolved palette: selected theme with the accent override applied.
const Palette& pal();
void apply(uint8_t themeIndex, uint8_t accentIndex);

const char* themeName(uint8_t index);
const char* accentName(uint8_t index);
// Swatch colour for the accent picker; index 0 returns the accent of themeIndex.
uint16_t accentSwatch(uint8_t accentIndex, uint8_t themeIndex);
const Palette& themePalette(uint8_t index);

// ---- custom themes: plain text .nth files in /NOU/themes on SD or flash --------------------
constexpr uint8_t kMaxCustom = 8;
void reloadCustom();                      // scan the storage volumes
uint8_t customCount();
const char* customName(uint8_t i);
const Palette& customPalette(uint8_t i);
uint8_t customVolume(uint8_t i);          // Storage::Vol of the file
void applyByName(uint8_t builtinIndex, const char* customName, uint8_t accentIndex);
void applyPalette(const Palette& p);      // live preview (theme editor)
bool saveCustom(const char* name, const Palette& p);
bool deleteCustom(const char* name);
bool parseNth(const char* text, Palette& out, char* nameOut, size_t cap);
size_t formatNth(char* out, size_t cap, const char* name, const Palette& p);
bool installNthFile(uint8_t vol, const char* path);   // copy a .nth into /NOU/themes and reload

// Linear blend of two RGB565 colours, t = 0 -> a, t = 255 -> b.
uint16_t lerp565(uint16_t a, uint16_t b, uint8_t t);

}  // namespace Theme
