#include "UI/Pickers.h"

#include <Arduino.h>
#include <stdio.h>
#include <utility>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "UI/Gfx.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;

NumberInputScreen::NumberInputScreen(const char* title, int minV, int maxV, int value, const char* unit, Callback cb)
    : title_(title), min_(minV), max_(maxV), value_(clampi(value, minV, maxV)), unit_(unit ? unit : ""), cb_(std::move(cb)) {}

void NumberInputScreen::onInput(AppContext& ctx, Key key) {
  switch (key) {
    case Key::Next:
    case Key::Prev: {
      const uint32_t now = millis();
      const bool fast = (now - lastTurn_) < 90 && (max_ - min_) > 60;
      lastTurn_ = now;
      const int d = (fast ? 5 : 1) * (key == Key::Next ? 1 : -1);
      value_ = clampi(value_ + d, min_, max_);
      break;
    }
    case Key::Select:
      ctx.nav->pop();
      if (cb_) cb_(ctx, true, value_);
      return;
    case Key::Back:
      ctx.nav->pop();
      if (cb_) cb_(ctx, false, value_);
      return;
    default: break;
  }
  ctx.nav->invalidate();
}

void NumberInputScreen::onDraw(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  char b[24];
  snprintf(b, sizeof(b), "%d", value_);
  Gfx::text(g, Font::Large, b, 160, 70, p.text, MC_DATUM);
  if (unit_[0]) Gfx::text(g, Font::Small, unit_, 160, 100, p.textDim, MC_DATUM);
  Widgets::drawSlider(g, 40, 118, 240, 6, (value_ - min_) * 100 / maxi(1, max_ - min_));
  char r[40];
  snprintf(r, sizeof(r), "%d ... %d", min_, max_);
  Gfx::text(g, Font::Small, r, 160, 140, p.textDim, MC_DATUM);
  Widgets::drawHint(g, "Turn: change   Press: OK   Back: cancel");
}

ColorPickerScreen::ColorPickerScreen(const char* title, uint16_t c, Changed changed, Done done)
    : title_(title), changed_(std::move(changed)), done_(std::move(done)) {
  ch_[0] = (uint8_t)(((c >> 11) & 31) * 255 / 31);
  ch_[1] = (uint8_t)(((c >> 5) & 63) * 255 / 63);
  ch_[2] = (uint8_t)((c & 31) * 255 / 31);
}

uint16_t ColorPickerScreen::color() const { return Theme::rgb(ch_[0], ch_[1], ch_[2]); }

void ColorPickerScreen::onInput(AppContext& ctx, Key key) {
  switch (key) {
    case Key::Next:
    case Key::Prev: {
      const int d = key == Key::Next ? 8 : -8;
      ch_[active_] = (uint8_t)clampi((int)ch_[active_] + d, 0, 255);
      if (changed_) changed_(ctx, color());
      break;
    }
    case Key::Select:
      if (active_ < 2) {
        active_++;
      } else {
        ctx.nav->pop();
        if (done_) done_(ctx, true, color());
        return;
      }
      break;
    case Key::Back:
      if (active_ > 0) {
        active_--;
      } else {
        ctx.nav->pop();
        if (done_) done_(ctx, false, color());
        return;
      }
      break;
    default: break;
  }
  ctx.nav->invalidate();
}

void ColorPickerScreen::onDraw(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  static const char* const kNames[3] = {"Red", "Green", "Blue"};
  const uint16_t chCol[3] = {Theme::rgb(240, 70, 70), Theme::rgb(70, 210, 110), Theme::rgb(80, 130, 255)};
  g.fillRoundRect(14, 32, 70, 70, 8, color());
  g.drawRoundRect(14, 32, 70, 70, 8, p.line);
  for (int i = 0; i < 3; i++) {
    const int y = 34 + i * 26;
    const bool sel = i == active_;
    Gfx::text(g, Font::SmallBold, kNames[i], 94, y + 8, sel ? p.text : p.textDim, ML_DATUM);
    char v[8];
    snprintf(v, sizeof(v), "%u", (unsigned)ch_[i]);
    Gfx::text(g, Font::Small, v, 308, y + 8, sel ? p.text : p.textDim, MR_DATUM);
    const int bw = 118;
    g.fillRoundRect(154, y + 4, bw, 8, 4, p.line);
    g.fillRoundRect(154, y + 4, maxi(8, bw * ch_[i] / 255), 8, 4, chCol[i]);
    if (sel) g.drawRoundRect(151, y + 1, bw + 6, 14, 6, p.text);
  }
  char hex[16];
  const uint16_t c = color();
  snprintf(hex, sizeof(hex), "#%02X%02X%02X", (unsigned)(((c >> 11) & 31) * 255 / 31), (unsigned)(((c >> 5) & 63) * 255 / 63), (unsigned)((c & 31) * 255 / 31));
  Gfx::text(g, Font::Small, hex, 49, 116, p.textDim, MC_DATUM);
  Widgets::drawHint(g, "Turn: value   Press: next   Back: previous");
}
