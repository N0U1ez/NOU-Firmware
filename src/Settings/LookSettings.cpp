// Display, brightness and theme pages (including the on-device theme editor).
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Settings/Apply.h"
#include "Settings/Settings.h"
#include "Settings/SettingsScreens.h"
#include "UI/Gfx.h"
#include "UI/Keyboard.h"
#include "UI/ListScreen.h"
#include "UI/Pickers.h"
#include "UI/Screens.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;
using Widgets::ToastKind;

namespace {

// ------------------------------------------- display -------------------------------------------

class DisplaySettings : public ListScreen {
 public:
  DisplaySettings() : ListScreen("Display") {}

 protected:
  void rebuild(AppContext& ctx) override {
    const SettingsData& s = ctx.settings.get();
    clear();
    add("Menu style", s.menuStyle ? "List" : "Carousel", 0);
    add("Animations", s.animations ? "On" : "Off", 1);
    add("Text size", s.fontSize ? "Large" : "Normal", 2);
    add("Flip screen 180", s.flip ? "On" : "Off", 3);
  }
  void onItem(AppContext& ctx, int i) override {
    SettingsData& s = ctx.settings.edit();
    switch (at(i).tag) {
      case 0: s.menuStyle = !s.menuStyle; break;
      case 1: s.animations = !s.animations; break;
      case 2: s.fontSize = !s.fontSize; break;
      case 3: s.flip = !s.flip; SettingsApply::display(ctx); break;
    }
    rebuildKeepSelection(ctx);
  }
  const char* hint() const override { return "Changes apply immediately"; }
};

// ----------------------------------------- brightness ------------------------------------------

class BrightnessScreen : public Screen {
 public:
  const char* title() const override { return "Brightness"; }
  void onInput(AppContext& ctx, Key key) override {
    SettingsData& s = ctx.settings.edit();
    switch (key) {
      case Key::Next: s.brightness = (uint8_t)clampi(s.brightness + 5, 5, 100); break;
      case Key::Prev: s.brightness = (uint8_t)clampi(s.brightness - 5, 5, 100); break;
      case Key::Select:
      case Key::Back: ctx.nav->pop(); return;
      default: return;
    }
    ctx.display.setBrightness(s.brightness);
    ctx.nav->invalidate();
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    char b[16];
    snprintf(b, sizeof(b), "%d%%", ctx.settings.get().brightness);
    Gfx::text(g, Font::Large, b, 160, 70, p.text, MC_DATUM);
    Widgets::drawSlider(g, 40, 104, 240, 8, ctx.settings.get().brightness);
    Widgets::drawHint(g, "Turn: change   Press: done");
  }
};

// --------------------------------------- theme editor -------------------------------------------

struct Field {
  const char* label;
  uint16_t Theme::Palette::*member;
};
const Field kFields[] = {
    {"Background", &Theme::Palette::bg},     {"Panel", &Theme::Palette::panel},   {"Selected row", &Theme::Palette::panelHi},
    {"Lines", &Theme::Palette::line},        {"Text", &Theme::Palette::text},     {"Dim text", &Theme::Palette::textDim},
    {"Accent", &Theme::Palette::accent},     {"Accent 2", &Theme::Palette::accent2}, {"Text on accent", &Theme::Palette::onAccent},
    {"OK colour", &Theme::Palette::ok},      {"Warning", &Theme::Palette::warn},  {"Error", &Theme::Palette::err},
};
constexpr int kFieldCount = sizeof(kFields) / sizeof(kFields[0]);

class ThemeEditor : public ListScreen {
 public:
  ThemeEditor(const char* name, const Theme::Palette& base) : ListScreen("Edit Theme"), working_(base) {
    copyStr(name_, sizeof(name_), name);
    working_.name = name_;
  }
  void onEnter(AppContext& ctx) override {
    Theme::applyPalette(working_);
    ctx.nav->invalidate();
    ListScreen::onEnter(ctx);
  }
  void onResume(AppContext& ctx) override {
    Theme::applyPalette(working_);
    ListScreen::onResume(ctx);
  }

 protected:
  void onBack(AppContext& ctx) override {
    SettingsApply::theme(ctx);   // discard the preview
    ctx.nav->pop();
  }
  void rebuild(AppContext&) override {
    clear();
    add("Name", name_, 100, kLiChevron);
    for (int i = 0; i < kFieldCount; i++) add(kFields[i].label, "", i, kLiSwatch, working_.*(kFields[i].member));
    char b[8];
    snprintf(b, sizeof(b), "%u", (unsigned)working_.radius);
    add("Corner radius", b, 101);
    add("Glow", working_.glow ? "On" : "Off", 102);
    add("Save and use", "", 103);
    add("Delete theme", "", 104, kLiDim);
  }
  void onItem(AppContext& ctx, int i) override {
    const int tag = (int)at(i).tag;
    if (tag >= 0 && tag < kFieldCount) {
      const Field f = kFields[tag];
      ctx.nav->push(std::unique_ptr<Screen>(new ColorPickerScreen(
          f.label, working_.*(f.member),
          [this, f](AppContext& c, uint16_t col) {
            working_.*(f.member) = col;
            Theme::applyPalette(working_);
            c.nav->invalidate();
          },
          [this, f](AppContext& c, bool ok, uint16_t col) {
            if (ok) working_.*(f.member) = col;
            Theme::applyPalette(working_);
            c.nav->invalidate();
          })));
      return;
    }
    switch (tag) {
      case 100:
        ctx.nav->push(std::unique_ptr<Screen>(new TextInputScreen("Theme name", name_, 20, false, [this](AppContext& c, bool ok, const char* t) {
          if (ok && t[0]) copyStr(name_, sizeof(name_), t);
          (void)c;
        })));
        break;
      case 101:
        ctx.nav->push(std::unique_ptr<Screen>(new NumberInputScreen("Corner radius", 0, 16, working_.radius, "pixels", [this](AppContext& c, bool ok, int v) {
          if (ok) working_.radius = (uint8_t)v;
          Theme::applyPalette(working_);
          c.nav->invalidate();
        })));
        break;
      case 102:
        working_.glow = !working_.glow;
        Theme::applyPalette(working_);
        rebuildKeepSelection(ctx);
        break;
      case 103: {
        if (Theme::saveCustom(name_, working_)) {
          SettingsData& s = ctx.settings.edit();
          copyStr(s.customTheme, sizeof(s.customTheme), name_);
          SettingsApply::theme(ctx);
          ctx.nav->toast("Theme saved", ToastKind::Ok);
          ctx.nav->pop();
        } else {
          ctx.nav->toast("Could not save (no storage?)", ToastKind::Error);
        }
        break;
      }
      case 104:
        ctx.nav->push(std::unique_ptr<Screen>(new ConfirmDialog("Delete theme", "Remove this theme file?", "Delete", [this](AppContext& c, bool ok) {
          if (!ok) return;
          Theme::deleteCustom(name_);
          SettingsData& s = c.settings.edit();
          if (!strcmp(s.customTheme, name_)) s.customTheme[0] = '\0';
          SettingsApply::theme(c);
          c.nav->toast("Theme deleted", ToastKind::Ok);
          c.nav->pop();
        })));
        break;
    }
  }
  const char* hint() const override { return "Colours preview live; Back discards"; }

 private:
  Theme::Palette working_;
  char name_[24];
};

class ThemeEditList : public ListScreen {
 public:
  ThemeEditList() : ListScreen("Edit a Theme") {}

 protected:
  void rebuild(AppContext&) override {
    clear();
    for (int i = 0; i < Theme::customCount(); i++) add(Theme::customName((uint8_t)i), "", i, kLiChevron, Theme::customPalette((uint8_t)i).accent);
    if (count() == 0) add("No custom themes yet", "", -1, kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    const int t = (int)at(i).tag;
    if (t < 0) return;
    ctx.nav->push(std::unique_ptr<Screen>(new ThemeEditor(Theme::customName((uint8_t)t), Theme::customPalette((uint8_t)t))));
  }
};

// ------------------------------------------- themes --------------------------------------------

class ThemesScreen : public ListScreen {
 public:
  ThemesScreen() : ListScreen("Themes") {}

 protected:
  void rebuild(AppContext& ctx) override {
    const SettingsData& s = ctx.settings.get();
    const bool custom = s.customTheme[0] != '\0';
    clear();
    add("Built-in themes", "", -1, kLiHeader);
    for (uint8_t i = 0; i < Theme::kThemeCount; i++) {
      add(Theme::themeName(i), "", i, (uint8_t)(kLiSwatch | (!custom && s.theme == i ? kLiCheck : 0)), Theme::themePalette(i).accent);
    }
    if (Theme::customCount() > 0) {
      add("Custom themes", "", -1, kLiHeader);
      for (uint8_t i = 0; i < Theme::customCount(); i++) {
        add(Theme::customName(i), "", 100 + i, (uint8_t)(kLiSwatch | (custom && !strcmp(s.customTheme, Theme::customName(i)) ? kLiCheck : 0)), Theme::customPalette(i).accent);
      }
    }
    add("Accent colour", "", -1, kLiHeader);
    for (uint8_t i = 0; i < Theme::kAccentCount; i++) {
      add(Theme::accentName(i), "", 200 + i, (uint8_t)(kLiSwatch | (s.accent == i ? kLiCheck : 0)), Theme::accentSwatch(i, s.theme));
    }
    add("Create your own", "", -1, kLiHeader);
    add("New theme from the current one", "", 300, kLiChevron);
    if (Theme::customCount() > 0) add("Edit a custom theme", "", 301, kLiChevron);
  }
  void onItem(AppContext& ctx, int i) override {
    const int tag = (int)at(i).tag;
    SettingsData& s = ctx.settings.edit();
    if (tag >= 0 && tag < 100) {
      s.theme = (uint8_t)tag;
      s.customTheme[0] = '\0';
    } else if (tag >= 100 && tag < 200) {
      copyStr(s.customTheme, sizeof(s.customTheme), Theme::customName((uint8_t)(tag - 100)));
    } else if (tag >= 200 && tag < 300) {
      s.accent = (uint8_t)(tag - 200);
    } else if (tag == 300) {
      char name[24];
      snprintf(name, sizeof(name), "My theme %d", Theme::customCount() + 1);
      ctx.nav->push(std::unique_ptr<Screen>(new ThemeEditor(name, Theme::pal())));
      return;
    } else if (tag == 301) {
      ctx.nav->push(std::unique_ptr<Screen>(new ThemeEditList()));
      return;
    }
    SettingsApply::theme(ctx);
    rebuildKeepSelection(ctx);
  }
  const char* hint() const override { return "Custom themes live in /NOU/themes (.nth)"; }
};

}  // namespace

std::unique_ptr<Screen> makeDisplaySettings(AppContext&) { return std::unique_ptr<Screen>(new DisplaySettings()); }
std::unique_ptr<Screen> makeBrightnessSettings(AppContext&) { return std::unique_ptr<Screen>(new BrightnessScreen()); }
std::unique_ptr<Screen> makeThemeSettings(AppContext&) { return std::unique_ptr<Screen>(new ThemesScreen()); }
