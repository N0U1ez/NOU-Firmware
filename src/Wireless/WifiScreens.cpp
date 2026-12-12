#include <Arduino.h>
#include <WiFi.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <functional>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Settings/Settings.h"
#include "UI/Gfx.h"
#include "UI/Keyboard.h"
#include "UI/ListScreen.h"
#include "UI/Screens.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"
#include "Wireless/Wifi.h"
#include "Wireless/WirelessScreens.h"

using Gfx::Font;
using Widgets::ToastKind;

namespace {

const char* quality(int rssi) {
  if (rssi >= -55) return "Excellent";
  if (rssi >= -67) return "Good";
  if (rssi >= -75) return "Fair";
  if (rssi >= -85) return "Weak";
  return "Very weak";
}

const char* bandOf(int ch) { return ch >= 1 && ch <= 14 ? "2.4 GHz" : "5 GHz"; }

// ------------------------------------------ AP picker ------------------------------------------

class WifiPicker : public ListScreen {
 public:
  using Pick = std::function<void(AppContext&, const Wifi::Ap&)>;
  WifiPicker(const char* title, Pick pick) : ListScreen(title), pick_(std::move(pick)) {}
  void onEnter(AppContext& ctx) override {
    Wifi::startScan();
    wasBusy_ = true;
    ListScreen::onEnter(ctx);
  }
  bool onTick(AppContext& ctx, uint32_t now) override {
    bool changed = ListScreen::onTick(ctx, now);
    const bool busy = Wifi::scanning();
    if (busy != wasBusy_) {
      wasBusy_ = busy;
      rebuildKeepSelection(ctx);
      changed = true;
    }
    if (busy) animating_ = true;
    return changed;
  }

 protected:
  void rebuild(AppContext&) override {
    clear();
    add(Wifi::scanning() ? "Scanning..." : "Scan again", "", -1, Wifi::scanning() ? kLiDisabled : kLiChevron);
    for (int i = 0; i < Wifi::apCount(); i++) {
      const Wifi::Ap& a = Wifi::ap(i);
      char v[24];
      snprintf(v, sizeof(v), "%d dBm%s", (int)a.rssi, Wifi::isOpen(a) ? "" : " *");
      add(a.ssid[0] ? a.ssid : "(hidden network)", v, i, a.ssid[0] ? 0 : kLiDim);
    }
  }
  void onItem(AppContext& ctx, int i) override {
    if (at(i).tag < 0) {
      Wifi::startScan();
      rebuildKeepSelection(ctx);
      return;
    }
    const Wifi::Ap a = Wifi::ap((int)at(i).tag);
    pick_(ctx, a);
  }
  const char* hint() const override { return "* = password protected"; }

 private:
  Pick pick_;
  bool wasBusy_ = false;
};

// ---------------------------------------- network details -----------------------------------------

Wifi::Ap gDetail;

void detailProvider(AppContext&, InfoRows& r) {
  r.add("Name", "%s", gDetail.ssid[0] ? gDetail.ssid : "(hidden)");
  r.add("BSSID", "%s", gDetail.bssid);
  r.add("Signal", "%d dBm (%s)", (int)gDetail.rssi, quality(gDetail.rssi));
  r.add("Channel", "%d (%s)", (int)gDetail.channel, bandOf(gDetail.channel));
  r.add("Security", "%s", Wifi::authName(gDetail.auth));
}

// ----------------------------------------- signal graph ---------------------------------------------

class SignalGraph : public Screen {
 public:
  explicit SignalGraph(const Wifi::Ap& a) : ap_(a) {
    for (int i = 0; i < kN; i++) samples_[i] = -128;
  }
  const char* title() const override { return "Signal Monitor"; }
  bool keepAwake() const override { return true; }
  void onEnter(AppContext&) override { animating_ = false; }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Back || key == Key::Select) ctx.nav->pop();
  }
  bool onTick(AppContext&, uint32_t now) override {
    if (!Wifi::scanning() && (now - lastStart_) > 1200) {
      Wifi::startScan();
      lastStart_ = now;
      waiting_ = true;
    }
    if (waiting_ && Wifi::scanDone() && !Wifi::scanning()) {
      waiting_ = false;
      int v = -128;
      for (int i = 0; i < Wifi::apCount(); i++) {
        if (!strcmp(Wifi::ap(i).bssid, ap_.bssid)) { v = Wifi::ap(i).rssi; break; }
      }
      for (int i = 0; i + 1 < kN; i++) samples_[i] = samples_[i + 1];
      samples_[kN - 1] = (int16_t)v;
      return true;
    }
    return false;
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    const int cur = samples_[kN - 1];
    Gfx::textFit(g, Font::MediumBold, ap_.ssid[0] ? ap_.ssid : "(hidden)", 12, 36, 296, p.text, ML_DATUM);
    char b[40];
    if (cur > -128) {
      snprintf(b, sizeof(b), "%d dBm", cur);
      Gfx::text(g, Font::Large, b, 12, 70, p.accent2, ML_DATUM);
      Gfx::text(g, Font::Small, quality(cur), 306, 70, p.textDim, MR_DATUM);
    } else {
      Gfx::text(g, Font::Medium, waiting_ || Wifi::scanning() ? "Measuring..." : "Not in range", 12, 70, p.textDim, ML_DATUM);
    }
    Widgets::drawLineGraph(g, 12, 92, 296, 62, samples_, kN, -100, -30, p.accent);
    Gfx::text(g, Font::Small, "-30", 14, 97, p.textDim, ML_DATUM);
    Gfx::text(g, Font::Small, "-100", 14, 149, p.textDim, ML_DATUM);
  }

 private:
  static constexpr int kN = 60;
  Wifi::Ap ap_;
  int16_t samples_[kN];
  uint32_t lastStart_ = 0;
  bool waiting_ = false;
};

// ---------------------------------------- channel analyser ----------------------------------------

class Analyzer : public Screen {
 public:
  const char* title() const override { return "Wi-Fi Analyzer"; }
  bool keepAwake() const override { return !paused_; }
  void onEnter(AppContext&) override {
    Wifi::startScan();
    animating_ = false;
  }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Select) paused_ = !paused_;
    else if (key == Key::Back) ctx.nav->pop();
    ctx.nav->invalidate();
  }
  bool onTick(AppContext&, uint32_t now) override {
    if (Wifi::scanDone() && !Wifi::scanning() && !consumed_) {
      consumed_ = true;
      for (int c = 0; c < 14; c++) { best_[c] = -128; num_[c] = 0; }
      for (int i = 0; i < Wifi::apCount(); i++) {
        const Wifi::Ap& a = Wifi::ap(i);
        if (a.channel < 1 || a.channel > 13) continue;
        num_[a.channel]++;
        if (a.rssi > best_[a.channel]) best_[a.channel] = a.rssi;
      }
      total_ = Wifi::apCount();
      lastDone_ = now;
      return true;
    }
    if (!paused_ && !Wifi::scanning() && consumed_ && (now - lastDone_) > 800) {
      Wifi::startScan();
      consumed_ = false;
    }
    return false;
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    const int x0 = 22, y0 = 32, w = 286, h = 92;
    for (int i = 0; i <= 3; i++) g.drawFastHLine(x0, y0 + (h * i) / 3, w, Theme::lerp565(p.bg, p.line, 160));
    const int bw = w / 13;
    int bestCh = 1, bestScore = 1 << 20;
    for (int c = 1; c <= 13; c++) {
      const int x = x0 + (c - 1) * bw;
      if (best_[c] > -128) {
        const int bh = clampi((best_[c] + 100) * h / 70, 3, h);
        const uint16_t col = best_[c] >= -60 ? p.ok : (best_[c] >= -75 ? p.accent : p.textDim);
        g.fillRect(x + 3, y0 + h - bh, bw - 6, bh, col);
        char n[4];
        snprintf(n, sizeof(n), "%d", (int)num_[c]);
        Gfx::text(g, Font::Small, n, x + bw / 2, y0 + h - bh - 7, p.text, MC_DATUM);
      }
      char l[4];
      snprintf(l, sizeof(l), "%d", c);
      Gfx::text(g, Font::Small, l, x + bw / 2, y0 + h + 9, p.textDim, MC_DATUM);
      if (c == 1 || c == 6 || c == 11) {  // the non-overlapping channels
        int score = 0;
        for (int d = -4; d <= 4; d++) {
          const int cc = c + d;
          if (cc >= 1 && cc <= 13) score += num_[cc] * (5 - (d < 0 ? -d : d));
        }
        if (score < bestScore) { bestScore = score; bestCh = c; }
      }
    }
    Gfx::text(g, Font::Small, "-30", 2, y0, p.textDim, ML_DATUM);
    Gfx::text(g, Font::Small, "-100", 2, y0 + h, p.textDim, ML_DATUM);
    char b[64];
    if (total_ >= 0) snprintf(b, sizeof(b), "%d networks   quietest channel: %d", total_, bestCh);
    else snprintf(b, sizeof(b), "Scanning...");
    Gfx::textFit(g, Font::Small, b, 160, 156, 300, paused_ ? p.warn : p.textDim, MC_DATUM);
  }

 private:
  int8_t best_[14] = {-128, -128, -128, -128, -128, -128, -128, -128, -128, -128, -128, -128, -128, -128};
  uint8_t num_[14] = {0};
  int total_ = -1;
  bool paused_ = false, consumed_ = false;
  uint32_t lastDone_ = 0;
};

// --------------------------------------- network information ----------------------------------------

void netInfoProvider(AppContext& ctx, InfoRows& r) {
  const Wifi::State st = Wifi::state();
  r.add("Status", "%s", st == Wifi::State::Connected ? "Connected" : st == Wifi::State::Connecting ? "Connecting..." : st == Wifi::State::Hotspot ? "Hotspot only" : "Not connected");
  if (st == Wifi::State::Connected) {
    r.add("Network", "%s", Wifi::ssid());
    r.add("Signal", "%d dBm (%s)", Wifi::rssi(), quality(Wifi::rssi()));
    r.add("Channel", "%d", Wifi::channel());
    r.add("IP address", "%s", Wifi::localIp());
    r.add("Gateway", "%s", Wifi::gatewayIp());
    r.add("Subnet mask", "%s", Wifi::subnetMask());
    r.add("DNS", "%s", Wifi::dnsIp());
  } else if (Wifi::lastError()[0]) {
    r.add("Last error", "%s", Wifi::lastError());
  }
  r.add("MAC", "%s", Wifi::mac());
  r.add("Hostname", "%s", ctx.settings.get().hostname);
  if (Wifi::hotspotActive()) {
    r.add("Hotspot", "%s", Wifi::hotspotSsid());
    r.add("Hotspot IP", "%s", Wifi::hotspotIp());
  }
  r.add("Saved networks", "%d", Wifi::savedCount());
}

// ------------------------------------------ network tools ------------------------------------------

char gToolText[96];

class NetworkTools : public ListScreen {
 public:
  NetworkTools() : ListScreen("Network Tools") {}

 protected:
  void rebuild(AppContext&) override {
    clear();
    add("DNS lookup: example.com", "", 0);
    add("TCP connect: 1.1.1.1:443", "", 1);
    add("TCP connect: gateway:80", "", 2);
    add("TCP connect: custom...", "", 3, kLiChevron);
  }
  void onItem(AppContext& ctx, int i) override {
    if (!Wifi::connected()) {
      ctx.nav->push(makeNotice("Not connected", "Join a Wi-Fi network first (Settings > Wi-Fi)."));
      return;
    }
    const int tag = (int)at(i).tag;
    if (tag == 3) {
      ctx.nav->push(std::unique_ptr<Screen>(new TextInputScreen("host:port", "example.com:80", 60, false, [](AppContext& c, bool ok, const char* t) {
        if (!ok || !t[0]) return;
        static char hp[64];
        copyStr(hp, sizeof(hp), t);
        char* colon = strrchr(hp, ':');
        const int port = colon ? atoi(colon + 1) : 80;
        if (colon) *colon = '\0';
        run(c, hp, port > 0 && port < 65536 ? port : 80);
      })));
      return;
    }
    if (tag == 0) {
      ctx.nav->push(makeBusy("DNS", "Looking up example.com", [](AppContext& c) {
        IPAddress ip;
        const uint32_t t0 = millis();
        const bool ok = WiFi.hostByName("example.com", ip) == 1;
        if (ok) snprintf(gToolText, sizeof(gToolText), "example.com = %s (%lu ms)", ip.toString().c_str(), (unsigned long)(millis() - t0));
        else copyStr(gToolText, sizeof(gToolText), "Lookup failed");
        c.nav->push(makeNotice("DNS lookup", gToolText));
      }));
    } else if (tag == 1) {
      ctx.nav->push(makeBusy("TCP", "Connecting to 1.1.1.1:443", [](AppContext& c) { run(c, "1.1.1.1", 443); }));
    } else {
      ctx.nav->push(makeBusy("TCP", "Connecting to the gateway", [](AppContext& c) { run(c, Wifi::gatewayIp(), 80); }));
    }
  }

 private:
  static void run(AppContext& c, const char* host, int port) {
    WiFiClient cl;
    const uint32_t t0 = millis();
    const bool ok = cl.connect(host, (uint16_t)port, 3000);
    const uint32_t dt = millis() - t0;
    cl.stop();
    if (ok) snprintf(gToolText, sizeof(gToolText), "%s:%d reachable, %lu ms", host, port, (unsigned long)dt);
    else snprintf(gToolText, sizeof(gToolText), "%s:%d: no answer (%lu ms)", host, port, (unsigned long)dt);
    c.nav->push(makeNotice("TCP connect", gToolText));
  }
};

// -------------------------------------- connect flow (settings) --------------------------------------

class ConnectScreen : public Screen {
 public:
  explicit ConnectScreen(const char* ssid) { copyStr(ssid_, sizeof(ssid_), ssid); }
  const char* title() const override { return "Connecting"; }
  bool showBack() const override { return false; }
  bool keepAwake() const override { return true; }
  void onEnter(AppContext&) override { animating_ = true; }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Back) {   // give up
      Wifi::turnOff();
      ctx.nav->pop();
    }
  }
  bool onTick(AppContext& ctx, uint32_t) override {
    const Wifi::State st = Wifi::state();
    if (st == Wifi::State::Connecting) return true;
    animating_ = false;
    if (st == Wifi::State::Connected) {
      ctx.nav->toast("Connected and saved", ToastKind::Ok);
      ctx.nav->pop();   // this screen
      ctx.nav->pop();   // the network list below it
    } else {
      ctx.nav->toast(Wifi::lastError()[0] ? Wifi::lastError() : "Could not connect", ToastKind::Error, 2600);
      ctx.nav->pop();
    }
    return true;
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    const float a = (float)millis() / 250.0f;
    Gfx::arc(g, 160, 66, 20, 5, a * 57.3f, a * 57.3f + 250, p.accent2);
    Gfx::textFit(g, Font::MediumBold, ssid_, 160, 108, 290, p.text, MC_DATUM);
    Gfx::text(g, Font::Small, "Connecting...", 160, 130, p.textDim, MC_DATUM);
    Widgets::drawHint(g, "Back: cancel");
  }

 private:
  char ssid_[33];
};

}  // namespace

std::unique_ptr<Screen> makeWifiAnalyzer(AppContext&) { return std::unique_ptr<Screen>(new Analyzer()); }

std::unique_ptr<Screen> makeWifiNetworks(AppContext&) {
  return std::unique_ptr<Screen>(new WifiPicker("Wi-Fi Networks", [](AppContext& c, const Wifi::Ap& a) {
    gDetail = a;
    c.nav->push(std::unique_ptr<Screen>(new InfoScreen("Network Details", detailProvider, 0)));
  }));
}

std::unique_ptr<Screen> makeSignalMonitor(AppContext&) {
  return std::unique_ptr<Screen>(new WifiPicker("Signal Monitor", [](AppContext& c, const Wifi::Ap& a) {
    c.nav->push(std::unique_ptr<Screen>(new SignalGraph(a)));
  }));
}

std::unique_ptr<Screen> makeNetworkInfo(AppContext&) {
  return std::unique_ptr<Screen>(new InfoScreen("Network Information", netInfoProvider, 1000));
}

std::unique_ptr<Screen> makeNetworkTools(AppContext&) { return std::unique_ptr<Screen>(new NetworkTools()); }

std::unique_ptr<Screen> makeWifiConnectFlow(AppContext&) {
  return std::unique_ptr<Screen>(new WifiPicker("Join a Network", [](AppContext& c, const Wifi::Ap& a) {
    if (!a.ssid[0]) {
      c.nav->toast("Hidden networks: not supported", ToastKind::Warn);
      return;
    }
    static char ssid[33];
    copyStr(ssid, sizeof(ssid), a.ssid);
    if (Wifi::isOpen(a)) {
      Wifi::join(ssid, "", true);
      c.nav->push(std::unique_ptr<Screen>(new ConnectScreen(ssid)));
      return;
    }
    c.nav->push(std::unique_ptr<Screen>(new TextInputScreen("Wi-Fi password", "", 63, true, [](AppContext& cc, bool ok, const char* pw) {
      if (!ok) return;
      Wifi::join(ssid, pw, true);
      cc.nav->push(std::unique_ptr<Screen>(new ConnectScreen(ssid)));
    })));
  }));
}
