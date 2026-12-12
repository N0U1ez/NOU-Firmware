#include "Games/GameBase.h"

#include <Arduino.h>
#include <Preferences.h>
#include <stdio.h>
#include <string.h>

#include "Core/ScreenManager.h"
#include "Display/Display.h"
#include "Sound/Sound.h"
#include "UI/Gfx.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;

namespace {
constexpr uint32_t kStepMs = 33;
constexpr int kMaxStepsPerTick = 5;

uint32_t loadBest(uint8_t id) {
  Preferences p;
  if (!p.begin("nougame", true)) return 0;
  char k[8];
  snprintf(k, sizeof(k), "h%u", (unsigned)id);
  const uint32_t v = p.getUInt(k, 0);
  p.end();
  return v;
}

void storeBest(uint8_t id, uint32_t v) {
  Preferences p;
  if (!p.begin("nougame", false)) return;
  char k[8];
  snprintf(k, sizeof(k), "h%u", (unsigned)id);
  p.putUInt(k, v);
  p.end();
}
}  // namespace

GameBase::GameBase(uint8_t id, const char* name, const char* credits) : name_(name), credits_(credits), id_(id) {}

uint32_t GameBase::best() const { return loadBest(id_); }

void GameBase::onEnter(AppContext& ctx) {
  ctx_ = &ctx;
  state_ = State::Intro;
  animating_ = false;
}

void GameBase::startGame() {
  score_ = 0;
  now_ = 0;
  acc_ = 0;
  newBest_ = false;
  over_[0] = '\0';
  resetGame();
  state_ = State::Playing;
  last_ = millis();
  animating_ = true;
}

void GameBase::finish(const char* message) {
  if (state_ != State::Playing) return;
  copyStr(over_, sizeof(over_), message);
  state_ = State::Over;
  animating_ = false;
  const uint32_t b = best();
  const uint32_t s = score_ > 0 ? (uint32_t)score_ : 0;
  if (s > 0 && (b == 0 || (lowerIsBetter() ? s < b : s > b))) {
    storeBest(id_, s);
    newBest_ = true;
  }
  Sound::beep(newBest_ ? 1500 : 300, 160);
}

void GameBase::onInput(AppContext& ctx, Key key) {
  ctx_ = &ctx;
  switch (state_) {
    case State::Intro:
      if (key == Key::Back) ctx.nav->pop();
      else if (key == Key::Select) startGame();
      break;
    case State::Over:
      if (key == Key::Back) ctx.nav->pop();
      else if (key == Key::Select) startGame();
      break;
    case State::Paused:
      if (key == Key::Next) pauseSel_ = (pauseSel_ + 1) % 3;
      else if (key == Key::Prev) pauseSel_ = (pauseSel_ + 2) % 3;
      else if (key == Key::Back) { state_ = State::Playing; last_ = millis(); animating_ = true; }
      else if (key == Key::Select) {
        if (pauseSel_ == 0) { state_ = State::Playing; last_ = millis(); animating_ = true; }
        else if (pauseSel_ == 1) startGame();
        else ctx.nav->pop();
      }
      break;
    case State::Playing:
      if (key == Key::Back) {
        state_ = State::Paused;
        pauseSel_ = 0;
        animating_ = false;
      } else {
        if (key == Key::Select) {
          const uint32_t t = millis();
          inputDouble_ = (t - lastSelect_) < 280;
          lastSelect_ = t;
        }
        onKey(key);
      }
      break;
  }
  ctx.nav->invalidate();
}

bool GameBase::onTick(AppContext&, uint32_t nowMs) {
  if (state_ != State::Playing) return false;
  acc_ += nowMs - last_;
  last_ = nowMs;
  int steps = 0;
  while (acc_ >= kStepMs && state_ == State::Playing && steps < kMaxStepsPerTick) {
    update(kStepMs);
    now_ += kStepMs;
    acc_ -= kStepMs;
    steps++;
  }
  if (acc_ > kStepMs * 8) acc_ = 0;   // fell far behind: drop the backlog
  return true;
}

void GameBase::drawScore(TFT_eSPI& g, const char* label) {
  const Theme::Palette& p = Theme::pal();
  char b[40];
  snprintf(b, sizeof(b), "%s %d", label, score_);
  Gfx::text(g, Font::SmallBold, b, 312, 31, p.text, MR_DATUM);
}

void GameBase::onDraw(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  char b[64];
  if (state_ == State::Intro) {
    Widgets::drawPanel(g, 16, 28, 288, 124);
    Gfx::text(g, Font::MediumBold, name_, 160, 46, p.accent2, MC_DATUM);
    char lines[6][Gfx::kLineLen];
    const int n = Gfx::wrap(g, Font::Small, credits_, 264, lines, 4);
    for (int i = 0; i < n; i++) Gfx::text(g, Font::Small, lines[i], 160, 68 + i * 16, p.textDim, MC_DATUM);
    const uint32_t bs = best();
    if (bs) snprintf(b, sizeof(b), "Best: %lu", (unsigned long)bs);
    else snprintf(b, sizeof(b), "No score yet");
    Gfx::text(g, Font::SmallBold, b, 160, 138, p.text, MC_DATUM);
    Widgets::drawHint(g, "Press: start   Back: exit");
    return;
  }
  draw(g);
  if (state_ == State::Over) {
    Widgets::drawPanel(g, 50, 50, 220, 84);
    Gfx::textFit(g, Font::MediumBold, over_, 160, 70, 200, p.accent2, MC_DATUM);
    snprintf(b, sizeof(b), "Score %d%s", score_, newBest_ ? "   NEW BEST!" : "");
    Gfx::text(g, Font::Small, b, 160, 94, newBest_ ? p.ok : p.text, MC_DATUM);
    Gfx::text(g, Font::Small, "Press: again   Back: exit", 160, 116, p.textDim, MC_DATUM);
  } else if (state_ == State::Paused) {
    static const char* const kItems[3] = {"Resume", "Restart", "Exit game"};
    Widgets::drawPanel(g, 90, 44, 140, 96);
    for (int i = 0; i < 3; i++) {
      const int y = 62 + i * 26;
      if (i == pauseSel_) Widgets::drawRowHighlight(g, 98, y - 11, 124, 22);
      Gfx::text(g, Font::Small, kItems[i], 160, y, i == pauseSel_ ? p.text : p.textDim, MC_DATUM);
    }
  }
}
