// Base class of everything that owns the display: menus, apps, dialogs.
#pragma once
#include <stdint.h>

#include "Core/AppContext.h"
#include "Core/Input.h"

class Screen {
 public:
  virtual ~Screen() {}

  virtual const char* title() const = 0;          // shown in the status bar
  virtual bool isOverlay() const { return false; }  // overlays are drawn over the screen below
  virtual bool showBack() const { return true; }    // back chevron in the status bar

  virtual void onEnter(AppContext&) {}
  virtual void onResume(AppContext&) {}             // the screen above was popped
  virtual void onInput(AppContext& ctx, Key key) = 0;
  // Runs every loop iteration. Return true when the screen needs a redraw.
  virtual bool onTick(AppContext&, uint32_t nowMs) { (void)nowMs; return false; }
  virtual void onDraw(AppContext& ctx) = 0;         // content area only (below the status bar)

  // True while the screen runs something that must not be interrupted by screen blanking or
  // auto power-off (transfers, games, live analysers...).
  virtual bool keepAwake() const { return false; }

  bool animating() const { return animating_; }     // keep redrawing at frame rate

 protected:
  bool animating_ = false;
};
