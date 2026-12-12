#include "UI/Gfx.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Core/Util.h"
#include "UI/Theme.h"

namespace Gfx {
namespace {

const GFXfont* fontPtr(Font f) {
  switch (f) {
    case Font::Small:      return &FreeSans9pt7b;
    case Font::SmallBold:  return &FreeSansBold9pt7b;
    case Font::Medium:     return &FreeSans12pt7b;
    case Font::MediumBold: return &FreeSansBold12pt7b;
    case Font::Large:      break;
  }
  return &FreeSansBold18pt7b;
}

inline int R(float v) { return (int)lroundf(v); }

}  // namespace

void text(TFT_eSPI& g, Font f, const char* s, int x, int y, uint16_t color, uint8_t datum) {
  g.setFreeFont(fontPtr(f));
  g.setTextColor(color);
  g.setTextDatum(datum);
  g.drawString(s, x, y);
}

int textWidth(TFT_eSPI& g, Font f, const char* s) {
  g.setFreeFont(fontPtr(f));
  return g.textWidth(s);
}

void textFit(TFT_eSPI& g, Font f, const char* s, int x, int y, int maxW, uint16_t color,
             uint8_t datum) {
  char buf[64];
  strncpy(buf, s, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';
  g.setFreeFont(fontPtr(f));
  if (g.textWidth(buf) <= maxW) {
    text(g, f, buf, x, y, color, datum);
    return;
  }
  size_t n = strlen(buf);
  while (n > 0) {
    n--;
    buf[n] = '\0';
    char tmp[68];
    snprintf(tmp, sizeof(tmp), "%s...", buf);
    if (g.textWidth(tmp) <= maxW) {
      text(g, f, tmp, x, y, color, datum);
      return;
    }
  }
}

int wrap(TFT_eSPI& g, Font f, const char* s, int maxW, char (*lines)[kLineLen], int maxLines) {
  g.setFreeFont(fontPtr(f));
  int count = 0;
  char cur[kLineLen] = {0};
  const char* p = s;
  while (*p && count < maxLines) {
    while (*p == ' ') p++;
    const char* w = p;
    while (*p && *p != ' ') p++;
    const size_t wl = (size_t)(p - w);
    if (wl == 0) break;
    char cand[kLineLen * 2];
    if (cur[0]) snprintf(cand, sizeof(cand), "%s %.*s", cur, (int)wl, w);
    else snprintf(cand, sizeof(cand), "%.*s", (int)wl, w);
    if (cur[0] && g.textWidth(cand) > maxW) {
      strncpy(lines[count], cur, kLineLen - 1);
      lines[count][kLineLen - 1] = '\0';
      count++;
      if (count >= maxLines) return count;
      snprintf(cur, sizeof(cur), "%.*s", (int)mini((int)wl, kLineLen - 1), w);
    } else {
      strncpy(cur, cand, kLineLen - 1);
      cur[kLineLen - 1] = '\0';
    }
  }
  if (cur[0] && count < maxLines) {
    strncpy(lines[count], cur, kLineLen - 1);
    lines[count][kLineLen - 1] = '\0';
    count++;
  }
  return count;
}

void roundRect(TFT_eSPI& g, int x, int y, int w, int h, int r, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  if (r <= 0) g.fillRect(x, y, w, h, color);
  else g.fillRoundRect(x, y, w, h, mini(r, mini(w, h) / 2), color);
}

void roundOutline(TFT_eSPI& g, int x, int y, int w, int h, int r, uint16_t color, int thickness) {
  for (int i = 0; i < thickness; i++) {
    const int ww = w - 2 * i, hh = h - 2 * i;
    if (ww <= 0 || hh <= 0) return;
    if (r <= 0) g.drawRect(x + i, y + i, ww, hh, color);
    else g.drawRoundRect(x + i, y + i, ww, hh, maxi(0, mini(r, mini(ww, hh) / 2) - i), color);
  }
}

void vGradient(TFT_eSPI& g, int x, int y, int w, int h, uint16_t top, uint16_t bottom) {
  for (int i = 0; i < h; i++) {
    const uint8_t t = (h <= 1) ? 0 : (uint8_t)((i * 255) / (h - 1));
    g.drawFastHLine(x, y + i, w, Theme::lerp565(top, bottom, t));
  }
}

void thickLine(TFT_eSPI& g, float x0, float y0, float x1, float y1, float width, uint16_t color,
               bool roundCaps) {
  const float dx = x1 - x0, dy = y1 - y0;
  const float len = sqrtf(dx * dx + dy * dy);
  const float half = width * 0.5f;
  if (len < 0.5f) {
    g.fillCircle(R(x0), R(y0), maxi(1, R(half)), color);
    return;
  }
  const float nx = -dy / len * half, ny = dx / len * half;
  const int ax = R(x0 + nx), ay = R(y0 + ny);
  const int bx = R(x0 - nx), by = R(y0 - ny);
  const int cx = R(x1 - nx), cy = R(y1 - ny);
  const int ex = R(x1 + nx), ey = R(y1 + ny);
  g.fillTriangle(ax, ay, bx, by, cx, cy, color);
  g.fillTriangle(ax, ay, cx, cy, ex, ey, color);
  if (roundCaps && half >= 1.2f) {
    g.fillCircle(R(x0), R(y0), R(half), color);
    g.fillCircle(R(x1), R(y1), R(half), color);
  }
}

void arc(TFT_eSPI& g, float cx, float cy, float radius, float width, float a0, float a1,
         uint16_t color) {
  const float ro = radius + width * 0.5f;
  const float ri = clampf(radius - width * 0.5f, 0.0f, radius);
  const int steps = maxi(3, (int)(fabsf(a1 - a0) / 7.0f));
  float pa = a0 * kPi / 180.0f;
  for (int i = 1; i <= steps; i++) {
    const float a = (a0 + (a1 - a0) * (float)i / (float)steps) * kPi / 180.0f;
    const int pox = R(cx + ro * cosf(pa)), poy = R(cy - ro * sinf(pa));
    const int pix = R(cx + ri * cosf(pa)), piy = R(cy - ri * sinf(pa));
    const int nox = R(cx + ro * cosf(a)), noy = R(cy - ro * sinf(a));
    const int nix = R(cx + ri * cosf(a)), niy = R(cy - ri * sinf(a));
    g.fillTriangle(pox, poy, pix, piy, nox, noy, color);
    g.fillTriangle(pix, piy, nix, niy, nox, noy, color);
    pa = a;
  }
}

}  // namespace Gfx
