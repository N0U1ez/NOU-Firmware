#include "UI/ListScreen.h"

#include <math.h>
#include <string.h>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Settings/Settings.h"
#include "UI/Gfx.h"
#include "UI/Icons.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;

void ListScreen::add(const char* label, const char* value, int32_t tag, uint8_t flags, uint16_t color) {
  if (items_.size() >= 200) return;
  Item it;
  copyStr(it.label, sizeof(it.label), label ? label : "");
  copyStr(it.value, sizeof(it.value), value ? value : "");
  it.tag = tag;
  it.flags = flags;
  it.color = color;
  items_.push_back(it);
}

int ListScreen::rowHeight(const AppContext& ctx) const { return ctx.settings.get().fontSize ? 32 : 26; }

int ListScreen::step(int from, int dir) const {
  const int n = count();
  int i = from;
  for (int k = 0; k < n; k++) {
    i += dir;
    if (i < 0 || i >= n) return from;
    if (!(items_[(size_t)i].flags & kLiHeader)) return i;
  }
  return from;
}

void ListScreen::finishBuild(AppContext& ctx, int keep) {
  const int rowH = rowHeight(ctx);
  const int reserved = hint() ? 14 : 0;
  const int visible = maxi(2, (Widgets::kContentH - 8 - reserved) / rowH);
  nav_.configure(count(), visible);
  int sel = clampi(keep, 0, maxi(0, count() - 1));
  if (count() > 0 && (items_[(size_t)sel].flags & kLiHeader)) {
    const int down = step(sel, +1);
    sel = down != sel ? down : step(sel, -1);
  } else if (keep == 0 && count() > 0 && (items_[(size_t)sel].flags & kLiDisabled)) {
    for (int i = 0; i < count(); i++) {  // start on the first usable row
      if (!(items_[(size_t)i].flags & (kLiDisabled | kLiHeader))) { sel = i; break; }
    }
  }
  nav_.select(sel);
  if (ctx.nav) ctx.nav->invalidate();
}

void ListScreen::onEnter(AppContext& ctx) {
  clear();
  rebuild(ctx);
  finishBuild(ctx, 0);
}

void ListScreen::onResume(AppContext& ctx) { rebuildKeepSelection(ctx); }

void ListScreen::rebuildKeepSelection(AppContext& ctx) {
  const int keep = nav_.selected();
  clear();
  rebuild(ctx);
  finishBuild(ctx, keep);
}

void ListScreen::onBack(AppContext& ctx) { ctx.nav->pop(); }

void ListScreen::onInput(AppContext& ctx, Key key) {
  switch (key) {
    case Key::Next: nav_.select(step(nav_.selected(), +1)); break;
    case Key::Prev: nav_.select(step(nav_.selected(), -1)); break;
    case Key::Select:
      if (count() > 0) {
        const Item& it = items_[(size_t)nav_.selected()];
        if (!(it.flags & (kLiDisabled | kLiHeader))) onItem(ctx, nav_.selected());
      }
      break;
    case Key::Back: onBack(ctx); break;
    default: break;
  }
  ctx.nav->invalidate();
}

bool ListScreen::onTick(AppContext& ctx, uint32_t nowMs) {
  const bool anim = ctx.settings.get().animations != 0 && ctx.display.buffered();
  const bool changed = nav_.update(nowMs, anim);
  animating_ = nav_.moving();
  return changed;
}

void ListScreen::onDraw(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  const bool large = ctx.settings.get().fontSize != 0;
  const Font f = large ? Font::Medium : Font::Small;
  const int rowH = rowHeight(ctx);
  const int y0 = Widgets::kContentY + 4;
  const int visible = nav_.visible();

  if (count() > 0 && !(items_[(size_t)nav_.selected()].flags & kLiHeader)) {
    const int hy = y0 + (int)lroundf((nav_.highlight() - (float)nav_.top()) * (float)rowH);
    Widgets::drawRowHighlight(g, 8, hy, 296, rowH - 2);
  }
  for (int i = 0; i < visible; i++) {
    const int idx = nav_.top() + i;
    if (idx >= count()) break;
    const Item& it = items_[(size_t)idx];
    const bool sel = idx == nav_.selected();
    const int cy = y0 + i * rowH + (rowH - 2) / 2;
    if (it.flags & kLiHeader) {
      Gfx::text(g, Font::SmallBold, it.label, 16, cy, p.accent2, ML_DATUM);
      g.drawFastHLine(16 + Gfx::textWidth(g, Font::SmallBold, it.label) + 8, cy, 288 - Gfx::textWidth(g, Font::SmallBold, it.label) - 24, p.line);
      continue;
    }
    const bool dim = (it.flags & (kLiDisabled | kLiDim)) != 0;
    int right = 296;
    if (it.flags & kLiChevron) {
      Icons::draw(g, Icon::Chevron, 292, cy, 12, sel ? p.accent : p.textDim, p.accent, sel ? p.panelHi : p.bg);
      right = 276;
    } else if (it.flags & kLiCheck) {
      Icons::draw(g, Icon::Check, 290, cy, 14, p.ok, p.ok, sel ? p.panelHi : p.bg);
      right = 274;
    } else if (it.flags & kLiSwatch) {
      g.fillCircle(289, cy, 6, it.color);
      g.drawCircle(289, cy, 6, p.line);
      right = 276;
    }
    int valueW = 0;
    if (it.value[0]) {
      const int labelW = Gfx::textWidth(g, f, it.label);
      const int room = clampi(right - 22 - labelW - 12, 90, 230);
      valueW = mini(Gfx::textWidth(g, Font::Small, it.value), room);
      Gfx::textFit(g, Font::Small, it.value, right, cy, room, sel ? p.accent2 : p.textDim, MR_DATUM);
    }
    const int labelMax = right - 22 - (valueW ? valueW + 10 : 0);
    Gfx::textFit(g, f, it.label, 22, cy, labelMax, dim ? p.textDim : p.text, ML_DATUM);
  }
  Widgets::drawScrollbar(g, 313, y0, visible * rowH, count(), visible, (float)nav_.top());
  if (const char* h = hint()) Widgets::drawHint(g, h);
}
