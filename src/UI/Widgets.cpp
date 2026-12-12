#include "UI/Widgets.h"

#include <math.h>
#include <stdio.h>

#include "Core/Util.h"
#include "UI/Gfx.h"
#include "UI/Icons.h"
#include "UI/Theme.h"

namespace Widgets {
namespace {

using Gfx::Font;

int pillRadius(int h) {
  const Theme::Palette& p = Theme::pal();
  if (p.radius == 0) return 0;
  return p.radius >= 8 ? h / 2 : p.radius;
}

}  // namespace

void drawStatusBar(TFT_eSPI& g, const StatusInfo& s, const char* title, bool showBack) {
  const Theme::Palette& p = Theme::pal();
  const int cy = 10;
  g.fillRect(0, 0, kScreenW, kStatusH, p.panel);
  g.drawFastHLine(0, kStatusH - 1, kScreenW, p.line);

  // Measure first: the screen title has priority, so the clock and then the battery
  // percentage are dropped when a long title would not fit next to them.
  const int titleX = 8 + (showBack ? 18 : 0);
  const int titleW = Gfx::textWidth(g, Font::SmallBold, title);
  char batBuf[16] = "";
  char timeBuf[8] = "";
  int batTextW = 0, timeW = 0;
  if (s.batteryPercent >= 0) {
    snprintf(batBuf, sizeof(batBuf), "%d%%", s.batteryPercent);
    batTextW = Gfx::textWidth(g, Font::Small, batBuf) + 6;
  }
  if (s.timeValid) {
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", (int)s.hour, (int)s.minute);
    timeW = Gfx::textWidth(g, Font::Small, timeBuf) + 10;
  }
  const int batIconW = s.batteryPercent >= 0 ? 32 : 0;  // 22 px glyph + 10 px gap
  const int webW = s.web ? Gfx::textWidth(g, Font::Small, "WEB") + 6 : 0;
  int avail = (kScreenW - 8) - batIconW - batTextW - 24 - timeW - webW - 6 - titleX;
  bool showTime = s.timeValid;
  bool showBatText = s.batteryPercent >= 0;
  if (titleW > avail && showTime) {
    showTime = false;
    avail += timeW;
  }
  if (titleW > avail && showBatText) {
    showBatText = false;
    avail += batTextW;
  }

  // Right-hand cluster is laid out from the right edge towards the left.
  int rx = kScreenW - 8;
  if (s.batteryPercent >= 0) {
    if (showBatText) {
      Gfx::text(g, Font::Small, batBuf, rx, cy, p.text, MR_DATUM);
      rx -= batTextW;
    }
    const int bx = rx - 22;  // battery body 20 x 10, nub 2 x 4
    const uint16_t fill = s.batteryPercent <= 10   ? p.err
                          : s.batteryPercent <= 20 ? p.warn
                                                   : p.accent2;
    g.drawRoundRect(bx, cy - 5, 20, 10, 2, p.textDim);
    g.fillRect(bx + 20, cy - 2, 2, 4, p.textDim);
    g.fillRect(bx + 2, cy - 3, (clampi(s.batteryPercent, 0, 100) * 16) / 100, 6, fill);
    rx = bx - 10;
  }
  {
    const uint16_t col = s.wifi == WifiState::Connected    ? p.accent
                         : s.wifi == WifiState::Connecting ? p.warn
                                                           : Theme::lerp565(p.panel, p.textDim, 110);
    Icons::draw(g, Icon::Wireless, rx - 8, cy, 16, col, col, p.panel);
    rx -= 24;
  }
  if (s.web) {
    Gfx::text(g, Font::Small, "WEB", rx, cy, p.accent2, MR_DATUM);
    rx -= webW;
  }
  if (showTime) {
    Gfx::text(g, Font::Small, timeBuf, rx, cy, p.text, MR_DATUM);
    rx -= timeW;
  }

  int x = 8;
  if (showBack) {
    Icons::draw(g, Icon::Back, x + 5, cy, 14, p.accent, p.accent, p.panel);
    x += 18;
  }
  Gfx::textFit(g, Font::SmallBold, title, x, cy, rx - x - 6, p.text, ML_DATUM);
}

void drawToast(TFT_eSPI& g, const char* text, ToastKind kind) {
  const Theme::Palette& p = Theme::pal();
  const uint16_t c = kind == ToastKind::Ok     ? p.ok
                     : kind == ToastKind::Warn ? p.warn
                     : kind == ToastKind::Error ? p.err
                                                : p.accent;
  const int h = 26;
  const int w = mini(Gfx::textWidth(g, Font::Small, text) + 40, 304);
  const int x = (kScreenW - w) / 2;
  const int y = kScreenH - h - 4;
  const int r = pillRadius(h);
  Gfx::roundRect(g, x, y, w, h, r, p.panelHi);
  Gfx::roundOutline(g, x, y, w, h, r, c, 1);
  g.fillCircle(x + 14, y + h / 2, 4, c);
  Gfx::textFit(g, Font::Small, text, x + 26, y + h / 2, w - 34, p.text, ML_DATUM);
}

void drawPanel(TFT_eSPI& g, int x, int y, int w, int h) {
  const Theme::Palette& p = Theme::pal();
  Gfx::roundRect(g, x, y, w, h, p.radius, p.panel);
  Gfx::roundOutline(g, x, y, w, h, p.radius, p.line, 1);
}

void drawRowHighlight(TFT_eSPI& g, int x, int y, int w, int h) {
  const Theme::Palette& p = Theme::pal();
  Gfx::roundRect(g, x, y, w, h, mini((int)p.radius, 6), p.panelHi);
  g.fillRect(x + 1, y + 4, 3, h - 8, p.accent);
}

void drawScrollbar(TFT_eSPI& g, int x, int y, int h, int total, int visible, float top) {
  if (total <= visible || total <= 0) return;
  const Theme::Palette& p = Theme::pal();
  g.fillRect(x, y, 3, h, p.line);
  const int thumbH = maxi(10, (h * visible) / total);
  const float span = (float)(total - visible);
  const float t = span > 0 ? clampf(top / span, 0.0f, 1.0f) : 0.0f;
  const int ty = y + (int)lroundf(t * (float)(h - thumbH));
  g.fillRect(x, ty, 3, thumbH, p.accent);
}

void drawSlider(TFT_eSPI& g, int x, int y, int w, int h, int percent) {
  const Theme::Palette& p = Theme::pal();
  percent = clampi(percent, 0, 100);
  const int r = h / 2;
  Gfx::roundRect(g, x, y, w, h, r, p.line);
  const int fw = maxi(h, (w * percent) / 100);
  Gfx::roundRect(g, x, y, fw, h, r, p.accent);
  g.fillCircle(x + fw - r, y + r, r + 2, p.text);
}

void drawScrim(TFT_eSPI& g) {
  const Theme::Palette& p = Theme::pal();
  // 1-pixel checkerboard in the background colour = 50 % dim without blending.
  for (int y = 0; y < kScreenH; y++) {
    for (int x = y & 1; x < kScreenW; x += 2) g.drawPixel(x, y, p.bg);
  }
}

void drawHint(TFT_eSPI& g, const char* text) {
  const Theme::Palette& p = Theme::pal();
  Gfx::textFit(g, Font::Small, text, kScreenW / 2, kScreenH - 9, kScreenW - 12, p.textDim, MC_DATUM);
}

void drawLineGraph(TFT_eSPI& g, int x, int y, int w, int h, const int16_t* samples, int count, int vmin, int vmax,
                   uint16_t color) {
  const Theme::Palette& p = Theme::pal();
  g.drawRect(x, y, w, h, p.line);
  for (int i = 1; i < 4; i++) g.drawFastHLine(x + 1, y + (h * i) / 4, w - 2, Theme::lerp565(p.bg, p.line, 140));
  if (count < 2 || vmax <= vmin) return;
  int px = -1, py = -1;
  for (int i = 0; i < count; i++) {
    if (samples[i] < vmin) { px = -1; continue; }
    const int sx = x + 1 + (i * (w - 3)) / (count - 1);
    const int v = clampi(samples[i], vmin, vmax);
    const int sy = y + h - 2 - ((v - vmin) * (h - 3)) / (vmax - vmin);
    if (px >= 0) g.drawLine(px, py, sx, sy, color);
    px = sx;
    py = sy;
  }
}

void drawBar(TFT_eSPI& g, int x, int y, int w, int h, float fraction, uint16_t color) {
  const Theme::Palette& p = Theme::pal();
  fraction = clampf(fraction, 0.0f, 1.0f);
  g.fillRect(x, y, w, h, p.line);
  g.fillRect(x, y, (int)(fraction * (float)w), h, color);
}

}  // namespace Widgets
