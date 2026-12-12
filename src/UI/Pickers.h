// Small input screens: a number and a colour.
#pragma once
#include <functional>

#include "Core/Screen.h"

class NumberInputScreen : public Screen {
 public:
  using Callback = std::function<void(AppContext&, bool ok, int value)>;
  NumberInputScreen(const char* title, int minV, int maxV, int value, const char* unit, Callback cb);
  const char* title() const override { return title_; }
  void onInput(AppContext& ctx, Key key) override;
  void onDraw(AppContext& ctx) override;

 private:
  const char* title_;
  int min_, max_, value_;
  const char* unit_;
  Callback cb_;
  uint32_t lastTurn_ = 0;
};

class ColorPickerScreen : public Screen {
 public:
  using Changed = std::function<void(AppContext&, uint16_t color565)>;
  using Done = std::function<void(AppContext&, bool ok, uint16_t color565)>;
  ColorPickerScreen(const char* title, uint16_t initial565, Changed changed, Done done);
  const char* title() const override { return title_; }
  void onInput(AppContext& ctx, Key key) override;
  void onDraw(AppContext& ctx) override;

 private:
  uint16_t color() const;
  const char* title_;
  uint8_t ch_[3];
  int active_ = 0;   // 0 red, 1 green, 2 blue
  Changed changed_;
  Done done_;
};
