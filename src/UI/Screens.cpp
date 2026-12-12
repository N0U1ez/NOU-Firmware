#include "UI/Screens.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <utility>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Settings/Settings.h"
#include "UI/Gfx.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;

// ============================== InfoRows / InfoScreen ===============================

void InfoRows::add(const char* label, const char* fmt, ...) {
  if (count >= kMax) return;
  InfoRow& r = row[count++];
  strncpy(r.label, label, sizeof(r.label) - 1);
  r.label[sizeof(r.label) - 1] = '\0';
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(r.value, sizeof(r.value), fmt, ap);
  va_end(ap);
}

InfoScreen::InfoScreen(const char* title, InfoProvider provider, uint32_t refreshMs)
    : title_(title), provider_(provider), refreshMs_(refreshMs) {}

void InfoScreen::onEnter(AppContext& ctx) {
  rows_.count = 0;
  provider_(ctx, rows_);
  lastRefresh_ = millis();
}

void InfoScreen::onInput(AppContext& ctx, Key key) {
  const int visible = Widgets::kContentH / 24;
  const int maxTop = maxi(0, rows_.count - visible);
  switch (key) {
    case Key::Next: top_ = mini(top_ + 1, maxTop); break;
    case Key::Prev: top_ = maxi(top_ - 1, 0); break;
    case Key::Select:
    case Key::Back: ctx.nav->pop(); break;
    default: break;
  }
}

bool InfoScreen::onTick(AppContext& ctx, uint32_t nowMs) {
  if (refreshMs_ == 0 || (nowMs - lastRefresh_) < refreshMs_) return false;
  lastRefresh_ = nowMs;
  rows_.count = 0;
  provider_(ctx, rows_);
  return true;
}

void InfoScreen::onDraw(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  const int rowH = 24;
  const int visible = Widgets::kContentH / rowH;
  const int y0 = Widgets::kContentY + 2;
  for (int i = 0; i < visible; i++) {
    const int idx = top_ + i;
    if (idx >= rows_.count) break;
    const InfoRow& r = rows_.row[idx];
    const int y = y0 + i * rowH;
    const int cy = y + rowH / 2;
    Gfx::textFit(g, Font::Small, r.label, 12, cy, 128, p.textDim, ML_DATUM);
    const int lw = mini(Gfx::textWidth(g, Font::Small, r.label), 128);
    Gfx::textFit(g, Font::Small, r.value, 302, cy, 302 - (12 + lw + 12), p.text, MR_DATUM);
    g.drawFastHLine(10, y + rowH - 1, 294, p.line);
  }
  Widgets::drawScrollbar(g, 313, y0, visible * rowH, rows_.count, visible, (float)top_);
}

// ================================== PlannedScreen ===================================

void PlannedScreen::onInput(AppContext& ctx, Key key) {
  if (key == Key::Select || key == Key::Back) ctx.nav->pop();
}

void PlannedScreen::onDraw(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  const int x = 14, y = 32, w = 292, h = 122;
  Widgets::drawPanel(g, x, y, w, h);
  char ph[24] = "";
  int phW = 0;
  if (phase_ > 0) {
    snprintf(ph, sizeof(ph), "Phase %u", (unsigned)phase_);
    phW = Gfx::textWidth(g, Font::Small, ph) + 10;
    Gfx::text(g, Font::Small, ph, x + w - 14, y + 20, p.textDim, MR_DATUM);
  }
  Gfx::textFit(g, Font::MediumBold, title_, x + 14, y + 20, w - 28 - phW, p.text, ML_DATUM);

  const char* tag = "NOT IMPLEMENTED YET";
  const int tagH = 22, tagX = x + 14, tagY = y + 38;
  const int tagW = Gfx::textWidth(g, Font::SmallBold, tag) + 20;
  Gfx::roundOutline(g, tagX, tagY, tagW, tagH, mini((int)p.radius, 6), p.warn, 1);
  Gfx::text(g, Font::SmallBold, tag, tagX + tagW / 2, tagY + tagH / 2, p.warn, MC_DATUM);

  char lines[3][Gfx::kLineLen];
  const int n = Gfx::wrap(g, Font::Small, plan_, w - 28, lines, 3);
  for (int i = 0; i < n; i++) {
    Gfx::textFit(g, Font::Small, lines[i], x + 14, y + 80 + i * 18, w - 28, p.textDim, ML_DATUM);
  }
  Widgets::drawHint(g, "Press to go back");
}

// ================================== ConfirmDialog ===================================

ConfirmDialog::ConfirmDialog(const char* title, const char* message, const char* okLabel,
                             Callback callback)
    : title_(title), message_(message), okLabel_(okLabel ? okLabel : "OK"), callback_(std::move(callback)),
      single_(okLabel == nullptr) {
  okSelected_ = single_;
}

void ConfirmDialog::onInput(AppContext& ctx, Key key) {
  switch (key) {
    case Key::Next:
    case Key::Prev:
      if (!single_) okSelected_ = !okSelected_;
      break;
    case Key::Select:
      ctx.nav->pop();
      if (callback_) callback_(ctx, okSelected_);
      break;
    case Key::Back:
      ctx.nav->pop();
      if (callback_) callback_(ctx, false);
      break;
    default: break;
  }
}

void ConfirmDialog::onDraw(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  if (ctx.display.buffered()) Widgets::drawScrim(g);  // per-pixel: only affordable in the back buffer
  const int x = 30, y = 30, w = 260, h = 112;
  Widgets::drawPanel(g, x, y, w, h);
  Gfx::roundOutline(g, x, y, w, h, p.radius, p.accent, 1);
  Gfx::textFit(g, Font::MediumBold, title_, x + 14, y + 20, w - 28, p.text, ML_DATUM);

  char lines[2][Gfx::kLineLen];
  const int n = Gfx::wrap(g, Font::Small, message_, w - 28, lines, 2);
  for (int i = 0; i < n; i++) {
    Gfx::textFit(g, Font::Small, lines[i], x + 14, y + 46 + i * 18, w - 28, p.textDim, ML_DATUM);
  }

  const int bw = 100, bh = 26, by = y + h - bh - 10;
  if (single_) {
    Gfx::roundRect(g, x + (w - bw) / 2, by, bw, bh, mini((int)p.radius, 8), p.accent);
    Gfx::text(g, Font::SmallBold, okLabel_, x + w / 2, by + bh / 2, p.onAccent, MC_DATUM);
    return;
  }
  const int bx0 = x + 14, bx1 = x + w - 14 - bw;
  const char* labels[2] = {"Cancel", okLabel_};
  const int xs[2] = {bx0, bx1};
  for (int i = 0; i < 2; i++) {
    const bool sel = (i == 1) == okSelected_;
    Gfx::roundRect(g, xs[i], by, bw, bh, mini((int)p.radius, 8), sel ? p.accent : p.panelHi);
    Gfx::text(g, Font::SmallBold, labels[i], xs[i] + bw / 2, by + bh / 2, sel ? p.onAccent : p.text,
              MC_DATUM);
  }
}

// ==================================== BusyScreen ====================================

BusyScreen::BusyScreen(const char* title, const char* message, Work work) : title_(title), work_(std::move(work)) {
  copyStr(message_, sizeof(message_), message);
}

bool BusyScreen::onTick(AppContext& ctx, uint32_t) {
  if (!drawn_ || done_) return false;
  done_ = true;
  animating_ = false;
  ctx.nav->pop();   // deferred: this object stays alive until the work below has finished
  if (work_) work_(ctx);
  return true;
}

void BusyScreen::onDraw(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  Widgets::drawPanel(g, 40, 50, 240, 70);
  Gfx::textFit(g, Font::Medium, message_, 160, 78, 216, p.text, MC_DATUM);
  Gfx::text(g, Font::Small, "Please wait...", 160, 102, p.textDim, MC_DATUM);
  drawn_ = true;
}

std::unique_ptr<Screen> makeNotice(const char* title, const char* message) {
  return std::unique_ptr<Screen>(new ConfirmDialog(title, message, nullptr, nullptr));
}

std::unique_ptr<Screen> makeBusy(const char* title, const char* message, BusyScreen::Work work) {
  return std::unique_ptr<Screen>(new BusyScreen(title, message, std::move(work)));
}
