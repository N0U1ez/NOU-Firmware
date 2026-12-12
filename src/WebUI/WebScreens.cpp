#include "WebUI/WebScreens.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Settings/Settings.h"
#include "Settings/SettingsScreens.h"
#include "UI/Gfx.h"
#include "UI/ListScreen.h"
#include "UI/Qr.h"
#include "UI/Screens.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"
#include "WebUI/Web.h"
#include "Wireless/Wifi.h"

using Gfx::Font;
using Widgets::ToastKind;

namespace {

// Connection card: address, PIN and a QR code of the address.
class TransferScreen : public Screen {
 public:
  const char* title() const override { return "Web Transfer"; }
  bool keepAwake() const override { return Web::running(); }
  void onEnter(AppContext& ctx) override {
    startedHere_ = !Web::running();
    if (startedHere_ && !Web::start()) ctx.nav->toast("Could not start the web server", ToastKind::Error);
  }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Back) {
      if (startedHere_) Web::stop();
      ctx.nav->pop();
    } else if (key == Key::Select) {
      showWifiQr_ = !showWifiQr_;
      ctx.nav->invalidate();
    } else if (key == Key::Next || key == Key::Prev) {
      Web::newPin();   // a new PIN logs everybody out
      ctx.nav->toast("New PIN", ToastKind::Ok);
    }
  }
  bool onTick(AppContext&, uint32_t now) override {
    if (now - last_ > 1000) { last_ = now; return true; }
    return false;
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    if (!Web::running()) {
      Gfx::text(g, Font::Medium, "Web server is not running", 160, 80, p.warn, MC_DATUM);
      return;
    }
    Gfx::text(g, Font::SmallBold, Web::onHotspot() ? "Device hotspot" : "Local network", 12, 34, p.accent2, ML_DATUM);
    if (Web::onHotspot()) {
      Gfx::text(g, Font::Small, "Wi-Fi", 12, 56, p.textDim, ML_DATUM);
      Gfx::textFit(g, Font::SmallBold, Wifi::hotspotSsid(), 62, 56, 110, p.text, ML_DATUM);
      Gfx::text(g, Font::Small, "Pass", 12, 74, p.textDim, ML_DATUM);
      Gfx::textFit(g, Font::SmallBold, Wifi::hotspotPass(), 62, 74, 110, p.text, ML_DATUM);
    }
    Gfx::text(g, Font::Small, "Open", 12, 92, p.textDim, ML_DATUM);
    Gfx::textFit(g, Font::SmallBold, Web::url(), 12, 108, 168, p.text, ML_DATUM);
    Gfx::text(g, Font::Small, "PIN", 12, 132, p.textDim, ML_DATUM);
    Gfx::text(g, Font::Large, Web::pin(), 52, 134, p.accent, ML_DATUM);
    char wifi[100];
    snprintf(wifi, sizeof(wifi), "WIFI:T:WPA;S:%s;P:%s;;", Wifi::hotspotSsid(), Wifi::hotspotPass());
    const bool wifiQr = showWifiQr_ && Web::onHotspot();
    Qr::draw(g, wifiQr ? wifi : Web::url(), 248, 94, 124, Theme::rgb(0, 0, 0), Theme::rgb(255, 255, 255));
    Widgets::drawHint(g, Web::onHotspot() ? "Press: QR type   Turn: new PIN" : "Turn: new PIN   Back: stop server");
  }

 private:
  bool startedHere_ = false;
  bool showWifiQr_ = false;
  uint32_t last_ = 0;
};

class WebSettings : public ListScreen {
 public:
  WebSettings() : ListScreen("Web UI") {}
  bool onTick(AppContext& ctx, uint32_t now) override {
    bool changed = ListScreen::onTick(ctx, now);
    if (now - last_ > 1000) { last_ = now; rebuildKeepSelection(ctx); changed = true; }
    return changed;
  }

 protected:
  void rebuild(AppContext& ctx) override {
    clear();
    add("Web server", Web::running() ? "Running" : "Stopped", 0);
    if (Web::running()) add("Show address and PIN", "", 1, kLiChevron);
    add("Start when Wi-Fi connects", ctx.settings.get().webAuto ? "On" : "Off", 2);
    add("Mode", Wifi::connected() ? "Local network" : "Hotspot", -1, kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    switch (at(i).tag) {
      case 0:
        if (Web::running()) Web::stop();
        else if (!Web::start()) ctx.nav->toast("Could not start the web server", ToastKind::Error);
        break;
      case 1: ctx.nav->push(makeWebTransfer(ctx)); return;
      case 2: ctx.settings.edit().webAuto = !ctx.settings.get().webAuto; break;
    }
    rebuildKeepSelection(ctx);
  }
  const char* hint() const override { return "Plain HTTP + PIN: use on trusted networks"; }

 private:
  uint32_t last_ = 0;
};

}  // namespace

std::unique_ptr<Screen> makeWebTransfer(AppContext&) { return std::unique_ptr<Screen>(new TransferScreen()); }
std::unique_ptr<Screen> makeWebSettings(AppContext&) { return std::unique_ptr<Screen>(new WebSettings()); }
