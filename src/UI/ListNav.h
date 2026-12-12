// Selection / scroll state for vertical lists, with a smoothly sliding highlight.
#pragma once
#include <stdint.h>

class ListNav {
 public:
  void configure(int count, int visibleRows);
  void move(int delta);                 // clamps at both ends
  void select(int index);
  int selected() const { return sel_; }
  int top() const { return top_; }
  int count() const { return count_; }
  int visible() const { return visible_; }
  // Fractional row index of the highlight (absolute, i.e. not relative to top()).
  float highlight() const { return hi_; }
  // Advances the highlight animation. Returns true when the highlight position changed
  // (including the final snap onto the target), i.e. when a redraw is needed.
  bool update(uint32_t nowMs, bool animate);
  bool moving() const { return hi_ != (float)sel_; }

 private:
  int count_ = 0;
  int visible_ = 5;
  int sel_ = 0;
  int top_ = 0;
  float hi_ = 0.0f;
  uint32_t last_ = 0;
};
