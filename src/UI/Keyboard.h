// On-screen keyboard for the rotary knob: turn to move, press to type.
#pragma once
#include <functional>

#include "Core/Screen.h"

class TextInputScreen : public Screen {
 public:
  using Callback = std::function<void(AppContext&, bool ok, const char* text)>;
  TextInputScreen(const char* title, const char* initial, size_t maxLen, bool secret, Callback cb);
  const char* title() const override { return title_; }
  void onInput(AppContext& ctx, Key key) override;
  void onDraw(AppContext& ctx) override;

 private:
  void press(AppContext& ctx);
  const char* keyLabel(int i, char* buf) const;
  const char* title_;
  char text_[130];
  size_t maxLen_;
  bool secret_;
  Callback cb_;
  int sel_ = 0;
  uint8_t page_ = 0;   // 0 lower case, 1 upper case, 2 digits and symbols
};
