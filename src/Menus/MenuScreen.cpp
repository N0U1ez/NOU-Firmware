#include "Menus/MenuScreen.h"

#include <math.h>
#include <stdio.h>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Menus/FeatureRegistry.h"
#include "Settings/Settings.h"
#include "UI/Gfx.h"
#include "UI/Icons.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;

bool MenuScreen::carousel(const AppContext& ctx) const {
  return isRoot_ && ctx.settings.get().menuStyle == 0;
}

void MenuScreen::configure(AppContext& ctx) {
  const bool large = ctx.settings.get().fontSize != 0;
  const int rowH = large ? 32 : 26;
  const int visible = carousel(ctx) ? 1 : (Widgets::kContentH - 8) / rowH;
  nav_.configure(node_->childCount, visible);
  pos_ = (float)nav_.selected();
}

void MenuScreen::onEnter(AppContext& ctx) { configure(ctx); }

void MenuScreen::onResume(AppContext& ctx) {
  const int keep = nav_.selected();
  configure(ctx);  // font size / menu style may have changed in a settings page
  nav_.select(keep);
  nav_.update(0, false);
  pos_ = (float)nav_.selected();
}

void MenuScreen::activate(AppContext& ctx) {
  const MenuNode& n = node_->children[nav_.selected()];
  if (n.children != nullptr) {
    ctx.nav->push(std::unique_ptr<Screen>(new MenuScreen(&n, false)));
  } else {
    ctx.nav->push(Features::create(ctx, n));
  }
}

void MenuScreen::onInput(AppContext& ctx, Key key) {
  switch (key) {
    case Key::Next: nav_.move(+1); break;
    case Key::Prev: nav_.move(-1); break;
    case Key::Select: activate(ctx); break;
    case Key::Back:
      if (!isRoot_) ctx.nav->pop();
      break;
    default: break;
  }
}

bool MenuScreen::onTick(AppContext& ctx, uint32_t now) {
  const bool anim = ctx.settings.get().animations != 0 && ctx.display.buffered();
  bool changed;
  if (carousel(ctx)) {
    const float before = pos_;
    const float target = (float)nav_.selected();
    const uint32_t dt = lastTick_ == 0 ? 16 : (uint32_t)(now - lastTick_);
    lastTick_ = now;
    if (!anim || fabsf(target - pos_) < 0.004f) {
      pos_ = target;
    } else {
      pos_ += (target - pos_) * (1.0f - expf(-(float)dt / 70.0f));
    }
    changed = pos_ != before;
    animating_ = pos_ != target;
  } else {
    changed = nav_.update(now, anim);
    animating_ = nav_.moving();
  }
  return changed;
}

void MenuScreen::onDraw(AppContext& ctx) {
  if (carousel(ctx)) drawCarousel(ctx);
  else drawList(ctx);
}

// ------------------------------------ list -----------------------------------------

void MenuScreen::drawList(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  const bool large = ctx.settings.get().fontSize != 0;
  const Font f = large ? Font::Medium : Font::Small;
  const int rowH = large ? 32 : 26;
  const int y0 = Widgets::kContentY + 4;
  const int visible = nav_.visible();

  const int hy = y0 + (int)lroundf((nav_.highlight() - (float)nav_.top()) * (float)rowH);
  Widgets::drawRowHighlight(g, 8, hy, 296, rowH - 2);

  const int textX = isRoot_ ? 46 : 22;
  for (int i = 0; i < visible; i++) {
    const int idx = nav_.top() + i;
    if (idx >= nav_.count()) break;
    const MenuNode& n = node_->children[idx];
    const bool sel = idx == nav_.selected();
    const int cy = y0 + i * rowH + (rowH - 2) / 2;
    if (isRoot_) {
      Icons::draw(g, n.icon, 28, cy, 20, sel ? p.accent : p.textDim, sel ? p.accent2 : p.textDim,
                  sel ? p.panelHi : p.bg);
    }
    Gfx::textFit(g, f, n.title, textX, cy, 238 - (textX - 22), p.text, ML_DATUM);
    if (n.children != nullptr) {
      Icons::draw(g, Icon::Chevron, 292, cy, 12, sel ? p.accent : p.textDim, p.accent, p.panel);
    }
  }
  Widgets::drawScrollbar(g, 313, y0, visible * rowH, nav_.count(), visible, (float)nav_.top());
}

// ---------------------------------- carousel ---------------------------------------

void MenuScreen::drawCarousel(AppContext& ctx) {
  TFT_eSPI& g = ctx.display.g();
  const Theme::Palette& p = Theme::pal();
  const int count = nav_.count();
  const int cx = Widgets::kScreenW / 2;
  const int cardCy = 68;
  const float spacing = 92.0f;

  const int lo = maxi(0, (int)floorf(pos_) - 2);
  const int hi = mini(count - 1, (int)ceilf(pos_) + 2);
  for (int idx = lo; idx <= hi; idx++) {
    const float off = (float)idx - pos_;
    const float dist = clampf(fabsf(off), 0.0f, 1.0f);
    const float focus = 1.0f - dist;
    const int size = (int)lroundf(54.0f + 26.0f * focus);  // 54 .. 80 px card
    const int x = cx + (int)lroundf(off * spacing) - size / 2;
    const int y = cardCy - size / 2;
    if (x + size < 14 || x > Widgets::kScreenW - 14) continue;  // no thin slivers at the edges
    const uint8_t dim = (uint8_t)(dist * 150.0f);
    const int cr = p.radius == 0 ? 0 : p.radius + 2;

    if (p.glow && focus > 0.55f) {
      const uint8_t a = (uint8_t)((focus - 0.55f) / 0.45f * 255.0f);
      Gfx::roundOutline(g, x - 4, y - 4, size + 8, size + 8, p.radius == 0 ? 0 : p.radius + 4,
                        Theme::lerp565(p.bg, p.accent, (uint8_t)(a / 8)), 2);
      Gfx::roundOutline(g, x - 2, y - 2, size + 4, size + 4, p.radius == 0 ? 0 : p.radius + 2,
                        Theme::lerp565(p.bg, p.accent, (uint8_t)(a / 4)), 2);
    }
    const uint16_t card = Theme::lerp565(p.panel, p.bg, (uint8_t)(dim / 2));
    Gfx::roundRect(g, x, y, size, size, cr, card);
    Gfx::roundOutline(g, x, y, size, size, cr,
                      Theme::lerp565(p.line, p.accent, (uint8_t)(focus * 255.0f)), focus > 0.5f ? 2 : 1);
    const MenuNode& n = node_->children[idx];
    Icons::draw(g, n.icon, x + size / 2, y + size / 2, (size * 6) / 10,
                Theme::lerp565(p.accent, p.bg, dim), Theme::lerp565(p.accent2, p.bg, dim), card);
  }

  const MenuNode& cur = node_->children[nav_.selected()];
  Gfx::text(g, Font::MediumBold, cur.title, cx, 128, p.text, MC_DATUM);
  char sub[24];
  if (cur.children) snprintf(sub, sizeof(sub), "%u item%s", (unsigned)cur.childCount, cur.childCount == 1 ? "" : "s");
  else snprintf(sub, sizeof(sub), "Open");
  Gfx::text(g, Font::Small, sub, cx, 146, p.textDim, MC_DATUM);

  const int dotGap = 12;
  const int x0 = cx - ((count - 1) * dotGap) / 2;
  for (int i = 0; i < count; i++) {
    const bool on = i == nav_.selected();
    g.fillCircle(x0 + i * dotGap, 162, on ? 3 : 2, on ? p.accent : p.line);
  }
}
