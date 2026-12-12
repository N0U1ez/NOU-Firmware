// Reusable UI components: status bar, toast, panels, slider, scrollbar...
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

#include "UI/StatusInfo.h"

namespace Widgets {

constexpr int kScreenW = 320;
constexpr int kScreenH = 170;
constexpr int kStatusH = 22;
constexpr int kContentY = 22;    // first row below the status bar
constexpr int kContentH = 148;   // kScreenH - kStatusH

enum class ToastKind : uint8_t { Info, Ok, Warn, Error };

void drawStatusBar(TFT_eSPI& g, const StatusInfo& s, const char* title, bool showBack);
void drawToast(TFT_eSPI& g, const char* text, ToastKind kind);
void drawPanel(TFT_eSPI& g, int x, int y, int w, int h);
void drawRowHighlight(TFT_eSPI& g, int x, int y, int w, int h);
// total/visible are item counts, top is the (fractional) index of the first visible item.
void drawScrollbar(TFT_eSPI& g, int x, int y, int h, int total, int visible, float top);
void drawSlider(TFT_eSPI& g, int x, int y, int w, int h, int percent);
void drawScrim(TFT_eSPI& g);  // dims the screen behind a dialog (call only on a back buffer)
void drawHint(TFT_eSPI& g, const char* text);
// Poly-line graph of `count` samples scaled between vmin and vmax (sample[i] < vmin = gap).
void drawLineGraph(TFT_eSPI& g, int x, int y, int w, int h, const int16_t* samples, int count, int vmin, int vmax,
                   uint16_t color);
void drawBar(TFT_eSPI& g, int x, int y, int w, int h, float fraction, uint16_t color);   // 0..1

}  // namespace Widgets
