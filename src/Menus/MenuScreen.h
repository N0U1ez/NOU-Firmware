// Menu screen: a focus carousel for the root menu, a scrolling list everywhere else.
#pragma once
#include "Core/Screen.h"
#include "Menus/MenuTree.h"
#include "UI/ListNav.h"

class MenuScreen : public Screen {
 public:
  MenuScreen(const MenuNode* node, bool isRoot) : node_(node), isRoot_(isRoot) {}

  const char* title() const override { return node_->title; }
  bool showBack() const override { return !isRoot_; }
  void onEnter(AppContext& ctx) override;
  void onResume(AppContext& ctx) override;
  void onInput(AppContext& ctx, Key key) override;
  bool onTick(AppContext& ctx, uint32_t nowMs) override;
  void onDraw(AppContext& ctx) override;

 private:
  bool carousel(const AppContext& ctx) const;
  void configure(AppContext& ctx);
  void activate(AppContext& ctx);
  void drawCarousel(AppContext& ctx);
  void drawList(AppContext& ctx);

  const MenuNode* node_;
  bool isRoot_;
  ListNav nav_;
  float pos_ = 0.0f;        // carousel position (fractional item index)
  uint32_t lastTick_ = 0;
};
