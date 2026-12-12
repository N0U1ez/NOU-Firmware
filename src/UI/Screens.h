// Generic screens reused all over the firmware: info table, "not implemented yet"
// panel and the confirmation dialog.
#pragma once
#include <functional>
#include <memory>
#include <stdarg.h>
#include <stdint.h>

#include "Core/Screen.h"
#include "UI/ListNav.h"

// ---- Info table: label / value rows, scrollable, optionally refreshed live ----------
struct InfoRow {
  char label[22];
  char value[44];
};

struct InfoRows {
  static constexpr int kMax = 20;
  InfoRow row[kMax];
  int count = 0;
  void add(const char* label, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
};

using InfoProvider = void (*)(AppContext& ctx, InfoRows& rows);

class InfoScreen : public Screen {
 public:
  InfoScreen(const char* title, InfoProvider provider, uint32_t refreshMs = 0);
  const char* title() const override { return title_; }
  void onEnter(AppContext& ctx) override;
  void onInput(AppContext& ctx, Key key) override;
  bool onTick(AppContext& ctx, uint32_t nowMs) override;
  void onDraw(AppContext& ctx) override;

 private:
  const char* title_;
  InfoProvider provider_;
  uint32_t refreshMs_;
  uint32_t lastRefresh_ = 0;
  InfoRows rows_;
  int top_ = 0;
};

// ---- Honest placeholder for menu entries that are not built yet --------------------
class PlannedScreen : public Screen {
 public:
  PlannedScreen(const char* title, uint8_t phase, const char* plan)
      : title_(title), phase_(phase), plan_(plan) {}
  const char* title() const override { return title_; }
  void onInput(AppContext& ctx, Key key) override;
  void onDraw(AppContext& ctx) override;

 private:
  const char* title_;
  uint8_t phase_;
  const char* plan_;
};

// ---- Modal confirmation dialog ------------------------------------------------------
class ConfirmDialog : public Screen {
 public:
  using Callback = std::function<void(AppContext&, bool confirmed)>;
  // okLabel == nullptr gives a notice with a single "OK" button.
  ConfirmDialog(const char* title, const char* message, const char* okLabel, Callback callback);
  const char* title() const override { return title_; }
  bool isOverlay() const override { return true; }
  void onInput(AppContext& ctx, Key key) override;
  void onDraw(AppContext& ctx) override;

 private:
  const char* title_;
  const char* message_;
  const char* okLabel_;
  Callback callback_;
  bool okSelected_ = false;  // starts on Cancel: the safe choice
  bool single_ = false;
};

// Draws "message" once, then runs `work` (blocking) and closes itself. For operations that take
// a second or two (formatting, copying, downloading) so the user sees what is happening.
class BusyScreen : public Screen {
 public:
  using Work = std::function<void(AppContext&)>;
  BusyScreen(const char* title, const char* message, Work work);
  const char* title() const override { return title_; }
  bool showBack() const override { return false; }
  void onEnter(AppContext&) override { animating_ = true; }
  void onInput(AppContext&, Key) override {}
  bool onTick(AppContext& ctx, uint32_t nowMs) override;
  void onDraw(AppContext& ctx) override;

 private:
  const char* title_;
  char message_[48];
  Work work_;
  bool drawn_ = false;
  bool done_ = false;
};

std::unique_ptr<Screen> makeNotice(const char* title, const char* message);
std::unique_ptr<Screen> makeBusy(const char* title, const char* message, BusyScreen::Work work);
