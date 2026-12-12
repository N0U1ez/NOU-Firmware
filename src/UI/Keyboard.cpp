#include "UI/Keyboard.h"

#include <string.h>
#include <utility>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "UI/Gfx.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;

namespace {
const char* const kPages[3] = {"abcdefghijklmnopqrstuvwxyz.-_@", "ABCDEFGHIJKLMNOPQRSTUVWXYZ.-_@", "1234567890!#$%&*()?-_=+/:;.,'~"};
constexpr int kChars = 30;
constexpr int kSpecial = 6;   // Aa, 12#, Space, Del, Esc, OK
const char* const kSpecialLabel[kSpecial] = {"Aa", "12#", "Space", "Del", "Esc", "OK"};
const int kSpecialW[kSpecial] = {46, 46, 90, 46, 36, 36};
}  // namespace

TextInputScreen::TextInputScreen(const char* title, const char* initial, size_t maxLen, bool secret, Callback cb)
    : title_(title), maxLen_(maxLen < sizeof(text_) - 1 ? maxLen : sizeof(text_) - 1), secret_(secret), cb_(std::move(cb)) {
  copyStr(text_, sizeof(text_), initial ? initial : "");
  if (strlen(text_) > maxLen_) text_[maxLen_] = '\0';
}

void TextInputScreen::press(AppContext& ctx) {
  const size_t len = strlen(text_);
  if (sel_ < kChars) {
    if (len < maxLen_) {
      text_[len] = kPages[page_][sel_];
      text_[len + 1] = '\0';
    }
    return;
  }
  switch (sel_ - kChars) {
    case 0: page_ = page_ == 0 ? 1 : 0; break;
    case 1: page_ = page_ == 2 ? 0 : 2; break;
    case 2:
      if (len < maxLen_) { text_[len] = ' '; text_[len + 1] = '\0'; }
      break;
    case 3:
      if (len) text_[len - 1] = '\0';
      break;
    case 4:
      ctx.nav->pop();
      if (cb_) cb_(ctx, false, "");
      break;
    default:
      ctx.nav->pop();
      if (cb_) cb_(ctx, true, text_);
      break;
  }
}

void TextInputScreen::onInput(AppContext& ctx, Key key) {
  const int total = kChars + kSpecial;
  switch (key) {
    case Key::Next: sel_ = (sel_ + 1) % total; break;
    case Key::Prev: sel_ = (sel_ + total - 1) % total; break;
    case Key::Select: press(ctx); break;
    case Key::Back: {
      const size_t len = strlen(text_);
      if (len) {
        text_[len - 1] = '\0';
      } else {
        ctx.nav->pop();
        if (cb_) cb_(ctx, false, "");
      }
      break;
    }
    default: break;
  }
  ctx.nav->invalidate();
}

void TextInputScreen::onDraw(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  // text field: the tail of the text, so the cursor is always visible
  Gfx::roundRect(g, 8, 26, 304, 26, mini((int)p.radius, 6), p.panel);
  char shown[40];
  const size_t len = strlen(text_);
  const size_t tail = len > 24 ? len - 24 : 0;
  copyStr(shown, sizeof(shown), text_ + tail);
  const int w = Gfx::textWidth(g, Font::Medium, shown);
  Gfx::text(g, Font::Medium, shown, 16, 39, p.text, ML_DATUM);
  g.fillRect(16 + w + 2, 31, 2, 16, p.accent2);
  char cnt[16];
  snprintf(cnt, sizeof(cnt), "%u/%u", (unsigned)len, (unsigned)maxLen_);
  Gfx::text(g, Font::Small, cnt, 304, 39, p.textDim, MR_DATUM);

  // keys: 3 rows of 10, then the special row
  const int y0 = 62, kh = 24;
  for (int i = 0; i < kChars; i++) {
    const int x = 10 + (i % 10) * 30, y = y0 + (i / 10) * (kh + 2);
    const bool sel = i == sel_;
    Gfx::roundRect(g, x, y, 28, kh, 4, sel ? p.accent : p.panel);
    char c[2] = {kPages[page_][i], 0};
    Gfx::text(g, Font::Small, c, x + 14, y + kh / 2, sel ? p.onAccent : p.text, MC_DATUM);
  }
  int x = 10;
  const int y = y0 + 3 * (kh + 2);
  for (int i = 0; i < kSpecial; i++) {
    const bool sel = sel_ == kChars + i;
    const bool active = (i == 0 && page_ == 1) || (i == 1 && page_ == 2);
    Gfx::roundRect(g, x, y, kSpecialW[i] - 2, kh, 4, sel ? p.accent : (active ? p.panelHi : p.panel));
    Gfx::text(g, Font::SmallBold, kSpecialLabel[i], x + (kSpecialW[i] - 2) / 2, y + kh / 2,
              sel ? p.onAccent : (i == kSpecial - 1 ? p.ok : p.text), MC_DATUM);
    x += kSpecialW[i];
  }
  (void)secret_;
}
