// Drawing helpers on top of TFT_eSPI: fonts, fitted text, rounded shapes, thick
// lines and arcs. Everything takes the draw target (back buffer or panel) explicitly.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

namespace Gfx {

constexpr float kPi = 3.14159265f;
constexpr int kLineLen = 48;  // max characters per wrapped line

enum class Font : uint8_t { Small, SmallBold, Medium, MediumBold, Large };

void text(TFT_eSPI& g, Font f, const char* s, int x, int y, uint16_t color, uint8_t datum = TL_DATUM);
// Like text() but shortens the string with "..." so it never exceeds maxW pixels.
void textFit(TFT_eSPI& g, Font f, const char* s, int x, int y, int maxW, uint16_t color,
             uint8_t datum = TL_DATUM);
int textWidth(TFT_eSPI& g, Font f, const char* s);
// Greedy word wrap; returns the number of lines written (each at most kLineLen-1 chars).
int wrap(TFT_eSPI& g, Font f, const char* s, int maxW, char (*lines)[kLineLen], int maxLines);

void roundRect(TFT_eSPI& g, int x, int y, int w, int h, int r, uint16_t color);
void roundOutline(TFT_eSPI& g, int x, int y, int w, int h, int r, uint16_t color, int thickness = 1);
void vGradient(TFT_eSPI& g, int x, int y, int w, int h, uint16_t top, uint16_t bottom);

void thickLine(TFT_eSPI& g, float x0, float y0, float x1, float y1, float width, uint16_t color,
               bool roundCaps = true);
// Arc around (cx, cy); angles in degrees, 0 = right, 90 = up (screen y grows downwards).
void arc(TFT_eSPI& g, float cx, float cy, float radius, float width, float a0, float a1,
         uint16_t color);

}  // namespace Gfx
