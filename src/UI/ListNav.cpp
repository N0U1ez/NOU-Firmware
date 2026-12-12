#include "UI/ListNav.h"

#include <math.h>

#include "Core/Util.h"

void ListNav::configure(int count, int visibleRows) {
  count_ = count < 0 ? 0 : count;
  visible_ = visibleRows < 1 ? 1 : visibleRows;
  select(sel_);
  hi_ = (float)sel_;
}

void ListNav::select(int index) {
  sel_ = clampi(index, 0, maxi(0, count_ - 1));
  if (sel_ < top_) top_ = sel_;
  if (sel_ >= top_ + visible_) top_ = sel_ - visible_ + 1;
  top_ = clampi(top_, 0, maxi(0, count_ - visible_));
}

void ListNav::move(int delta) { select(sel_ + delta); }

bool ListNav::update(uint32_t nowMs, bool animate) {
  const float before = hi_;
  const float target = (float)sel_;
  const uint32_t dt = last_ == 0 ? 16 : (uint32_t)(nowMs - last_);
  last_ = nowMs;
  if (!animate || fabsf(target - hi_) < 0.02f) {
    hi_ = target;
  } else {
    const float k = 1.0f - expf(-(float)dt / 55.0f);  // ~55 ms time constant
    hi_ += (target - hi_) * k;
  }
  return hi_ != before;
}
