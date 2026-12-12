// Host-simulator stand-in for TFT_eSPI: records every draw call as a text "display list"
// that render.py replays with PIL. Method names/signatures mirror the real library subset
// NOU Firmware uses; text metrics come from the real FreeSans fonts (font_metrics.h).
#pragma once
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <functional>
#include <string>
#include <vector>

#include "Arduino.h"
#include "SPI.h"
#include "font_metrics.h"

#define TFT_BLACK 0x0000
#define TFT_WHITE 0xFFFF
#define TL_DATUM 0
#define TC_DATUM 1
#define TR_DATUM 2
#define ML_DATUM 3
#define MC_DATUM 4
#define MR_DATUM 5
#define BL_DATUM 6
#define BC_DATUM 7
#define BR_DATUM 8

struct GFXfont { int idx; };
inline const GFXfont FreeSans9pt7b{0};
inline const GFXfont FreeSansBold9pt7b{1};
inline const GFXfont FreeSans12pt7b{2};
inline const GFXfont FreeSansBold12pt7b{3};
inline const GFXfont FreeSansBold18pt7b{4};

namespace hostsim {
inline std::vector<std::string> lastFrame;
inline std::function<void()> frameHook;
inline int frameCount = 0;
inline bool spriteFail = false;  // simulate a failed back-buffer allocation
}  // namespace hostsim

class TFT_eSPI {
 public:
  TFT_eSPI(int16_t w = TFT_WIDTH, int16_t h = TFT_HEIGHT) : nw_(w), nh_(h), w_(w), h_(h) {}
  virtual ~TFT_eSPI() {}

  void init(uint8_t = 0) {}
  static SPIClass& getSPIinstance() { static SPIClass s; return s; }
  void writecommand(uint8_t) {}
  void setRotation(uint8_t r) {
    rot_ = r;
    w_ = (r & 1) ? nh_ : nw_;
    h_ = (r & 1) ? nw_ : nh_;
  }
  int16_t width() { return w_; }
  int16_t height() { return h_; }

  void fillScreen(uint32_t c) { fillRect(0, 0, w_, h_, c); }
  void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c) {
    if (x <= 0 && y <= 0 && x + w >= w_ && y + h >= h_) ops_.clear();  // full clear = new frame
    rec("F %d %d %d %d %u", x, y, w, h, c);
  }
  void drawRect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c) { rec("R %d %d %d %d %u", x, y, w, h, c); }
  void fillRoundRect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { rec("FR %d %d %d %d %d %u", x, y, w, h, r, c); }
  void drawRoundRect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { rec("DR %d %d %d %d %d %u", x, y, w, h, r, c); }
  void drawFastHLine(int32_t x, int32_t y, int32_t w, uint32_t c) { rec("H %d %d %d %u", x, y, w, c); }
  void drawFastVLine(int32_t x, int32_t y, int32_t h, uint32_t c) { rec("V %d %d %d %u", x, y, h, c); }
  void drawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t c) { rec("L %d %d %d %d %u", x0, y0, x1, y1, c); }
  void fillCircle(int32_t x, int32_t y, int32_t r, uint32_t c) { rec("FC %d %d %d %u", x, y, r, c); }
  void drawCircle(int32_t x, int32_t y, int32_t r, uint32_t c) { rec("DC %d %d %d %u", x, y, r, c); }
  void fillTriangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t c) {
    rec("FT %d %d %d %d %d %d %u", x0, y0, x1, y1, x2, y2, c);
  }
  void drawPixel(int32_t x, int32_t y, uint32_t c) { rec("P %d %d %u", x, y, c); }

  void setTextColor(uint16_t c) { fg_ = c; }
  void setTextDatum(uint8_t d) { datum_ = d; }
  void setFreeFont(const GFXfont* f) { font_ = f ? f->idx : 0; }

  int16_t textWidth(const char* s) {
    int w = 0;
    for (const char* p = s; *p; p++) {
      const unsigned char c = (unsigned char)*p;
      if (c >= 32 && c < 127) w += kHostAdv[font_][c - 32];
    }
    return (int16_t)w;
  }
  int16_t drawString(const char* s, int32_t x, int32_t y) {
    rec("T %d %d %d %u %d %s", x, y, datum_, fg_, font_, s);
    return textWidth(s);
  }

 protected:
  void rec(const char* fmt, ...) {
    char buf[320];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    ops_.push_back(buf);
  }
  int16_t nw_, nh_, w_, h_;
  uint8_t rot_ = 0;
  uint16_t fg_ = 0xFFFF;
  uint8_t datum_ = TL_DATUM;
  int font_ = 0;
  std::vector<std::string> ops_;
  friend class TFT_eSprite;
};

class TFT_eSprite : public TFT_eSPI {
 public:
  explicit TFT_eSprite(TFT_eSPI*) : TFT_eSPI(0, 0) {}
  void* setColorDepth(int8_t) { return this; }
  void* createSprite(int16_t w, int16_t h, uint8_t = 1) {
    if (hostsim::spriteFail) return nullptr;
    w_ = nw_ = w;
    h_ = nh_ = h;
    const uint32_t bytes = (uint32_t)w * h * 2;
    hostsim::fakePsramFree -= bytes;
    return this;
  }
  void pushSprite(int32_t, int32_t) {
    hostsim::lastFrame = ops_;
    hostsim::frameCount++;
    if (hostsim::frameHook) hostsim::frameHook();
  }
};
