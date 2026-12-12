#include "Core/ScreenManager.h"

#include <Arduino.h>
#include <string.h>
#include <utility>

#include "Display/Display.h"
#include "UI/Theme.h"

ScreenManager::ScreenManager(AppContext& ctx) : ctx_(ctx) {
  ctx_.nav = this;
  stack_.reserve(8);
}

void ScreenManager::queue(Op&& op) {
  if (pendingCount_ >= kMaxPending) return;  // UI never queues this many; drop defensively
  pending_[pendingCount_++] = std::move(op);
}

void ScreenManager::push(std::unique_ptr<Screen> screen) {
  if (!screen) return;
  Op op;
  op.type = OpType::Push;
  op.screen = std::move(screen);
  queue(std::move(op));
}

void ScreenManager::pop() {
  Op op;
  op.type = OpType::Pop;
  queue(std::move(op));
}

void ScreenManager::popToRoot() {
  Op op;
  op.type = OpType::PopToRoot;
  queue(std::move(op));
}

void ScreenManager::applyPending() {
  // Work on a local copy: onEnter()/onResume() may queue further operations.
  while (pendingCount_ > 0) {
    Op local[kMaxPending];
    const int n = pendingCount_;
    for (int i = 0; i < n; i++) local[i] = std::move(pending_[i]);
    pendingCount_ = 0;
    for (int i = 0; i < n; i++) {
      switch (local[i].type) {
        case OpType::Push:
          stack_.push_back(std::move(local[i].screen));
          stack_.back()->onEnter(ctx_);
          break;
        case OpType::Pop:
          if (stack_.size() > 1) {
            stack_.pop_back();
            stack_.back()->onResume(ctx_);
          }
          break;
        case OpType::PopToRoot:
          if (stack_.size() > 1) {
            while (stack_.size() > 1) stack_.pop_back();
            stack_.back()->onResume(ctx_);
          }
          break;
      }
    }
    dirty_ = true;
  }
}

void ScreenManager::handleInput(Key key) {
  if (stack_.empty()) return;
  stack_.back()->onInput(ctx_, key);
  dirty_ = true;
  applyPending();
}

void ScreenManager::tick(uint32_t nowMs) {
  if (stack_.empty()) return;
  if (stack_.back()->onTick(ctx_, nowMs)) dirty_ = true;
  if (toastActive_ && (int32_t)(nowMs - toastUntil_) >= 0) {
    toastActive_ = false;
    dirty_ = true;
  }
  applyPending();
}

bool ScreenManager::needsFrame() const {
  if (stack_.empty()) return false;
  return dirty_ || stack_.back()->animating();
}

void ScreenManager::toast(const char* message, ToastKind kind, uint16_t durationMs) {
  strncpy(toastText_, message, sizeof(toastText_) - 1);
  toastText_[sizeof(toastText_) - 1] = '\0';
  toastKind_ = kind;
  toastUntil_ = millis() + durationMs;
  toastActive_ = true;
  dirty_ = true;
}

void ScreenManager::render(uint32_t nowMs) {
  (void)nowMs;
  if (!needsFrame()) return;
  TFT_eSPI& g = ctx_.display.g();
  const Theme::Palette& p = Theme::pal();

  // Draw from the topmost non-overlay screen upwards, so overlays (dialogs) always
  // sit on a freshly painted base and nothing depends on stale pixels.
  size_t base = stack_.size() - 1;
  while (base > 0 && stack_[base]->isOverlay()) base--;

  g.fillRect(0, 0, ctx_.display.width(), ctx_.display.height(), p.bg);
  Screen& baseScreen = *stack_[base];
  Widgets::drawStatusBar(g, ctx_.status, baseScreen.title(), baseScreen.showBack() && base > 0);
  for (size_t i = base; i < stack_.size(); i++) stack_[i]->onDraw(ctx_);
  if (toastActive_) Widgets::drawToast(g, toastText_, toastKind_);

  ctx_.display.flush();
  dirty_ = false;
}

bool ScreenManager::topTitleIs(const char* title) const {
  return !stack_.empty() && strcmp(stack_.back()->title(), title) == 0;
}
