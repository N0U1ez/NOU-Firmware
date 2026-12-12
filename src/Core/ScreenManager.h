// Owns the screen stack, routes input and paints frames.
//
// push()/pop() are deferred until the current callback returns, so a screen can
// safely close itself from inside onInput().
#pragma once
#include <memory>
#include <stddef.h>
#include <stdint.h>
#include <vector>

#include "Core/AppContext.h"
#include "Core/Screen.h"
#include "UI/Widgets.h"

class ScreenManager {
 public:
  using ToastKind = Widgets::ToastKind;

  explicit ScreenManager(AppContext& ctx);

  void push(std::unique_ptr<Screen> screen);
  void pop();
  void popToRoot();
  size_t depth() const { return stack_.size(); }

  void handleInput(Key key);
  void tick(uint32_t nowMs);
  bool needsFrame() const;
  bool keepAwake() const { return !stack_.empty() && stack_.back()->keepAwake(); }
  bool topTitleIs(const char* title) const;
  void render(uint32_t nowMs);
  void invalidate() { dirty_ = true; }

  void toast(const char* message, ToastKind kind = ToastKind::Info, uint16_t durationMs = 1800);

  // Applies queued push/pop operations immediately (App calls it after boot).
  void applyPending();

 private:
  enum class OpType : uint8_t { Push, Pop, PopToRoot };
  struct Op {
    OpType type = OpType::Pop;
    std::unique_ptr<Screen> screen;
  };
  static constexpr int kMaxPending = 6;

  void queue(Op&& op);

  AppContext& ctx_;
  std::vector<std::unique_ptr<Screen>> stack_;
  Op pending_[kMaxPending];
  int pendingCount_ = 0;
  bool dirty_ = true;

  char toastText_[48] = {0};
  ToastKind toastKind_ = ToastKind::Info;
  uint32_t toastUntil_ = 0;
  bool toastActive_ = false;
};
