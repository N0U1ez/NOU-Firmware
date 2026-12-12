// Wi-Fi, Bluetooth and Date & Time settings.
#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Settings/Apply.h"
#include "Settings/Settings.h"
#include "Settings/SettingsScreens.h"
#include "Time/TimeService.h"
#include "UI/Keyboard.h"
#include "UI/ListScreen.h"
#include "UI/Pickers.h"
#include "UI/Screens.h"
#include "UI/Widgets.h"
#include "Wireless/Ble.h"
#include "Wireless/Wifi.h"
#include "Wireless/WirelessScreens.h"

using Widgets::ToastKind;

namespace {

// ------------------------------------------ saved networks ------------------------------------------

class SavedNetworks : public ListScreen {
 public:
  SavedNetworks() : ListScreen("Saved Networks") {}

 protected:
  void rebuild(AppContext&) override {
    clear();
    for (int i = 0; i < Wifi::savedCount(); i++) add(Wifi::savedSsid(i), "", i, kLiChevron);
    if (count() == 0) add("No saved networks", "", -1, kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    const int idx = (int)at(i).tag;
    if (idx < 0) return;
    ctx.nav->push(std::unique_ptr<Screen>(new ConfirmDialog("Forget network", Wifi::savedSsid(idx), "Forget", [idx](AppContext& c, bool ok) {
      if (!ok) return;
      Wifi::forget(idx);
      c.nav->toast("Network forgotten", ToastKind::Ok);
    })));
  }
};

// ---------------------------------------------- Wi-Fi ----------------------------------------------

class WifiSettings : public ListScreen {
 public:
  WifiSettings() : ListScreen("Wi-Fi") {}
  bool onTick(AppContext& ctx, uint32_t now) override {
    bool changed = ListScreen::onTick(ctx, now);
    if (now - last_ > 700) {
      last_ = now;
      rebuildKeepSelection(ctx);
      changed = true;
    }
    return changed;
  }

 protected:
  void rebuild(AppContext& ctx) override {
    const SettingsData& s = ctx.settings.get();
    const Wifi::State st = Wifi::state();
    clear();
    if (st == Wifi::State::Connected) add("Connected", Wifi::ssid(), -1, kLiDisabled);
    else if (st == Wifi::State::Connecting) add("Connecting...", "", -1, kLiDisabled);
    else add("Not connected", Wifi::lastError(), -1, kLiDisabled);
    add("Scan and join a network", "", 0, kLiChevron);
    add("Saved networks", "", 1, kLiChevron);
    if (st != Wifi::State::Connected && st != Wifi::State::Connecting && Wifi::savedCount() > 0) add("Connect to a saved network", "", 2);
    if (st == Wifi::State::Connected || st == Wifi::State::Connecting) add("Disconnect", "", 3);
    add("Join at start-up", s.wifiAuto ? "On" : "Off", 4);
    add("Device name", s.hostname, 5, kLiChevron);
    if (st != Wifi::State::Off) add("Turn Wi-Fi off", "", 6, kLiDim);
  }
  void onItem(AppContext& ctx, int i) override {
    switch (at(i).tag) {
      case 0: ctx.nav->push(makeWifiConnectFlow(ctx)); return;
      case 1: ctx.nav->push(std::unique_ptr<Screen>(new SavedNetworks())); return;
      case 2:
        if (Wifi::connectSaved()) ctx.nav->toast("Looking for saved networks", ToastKind::Info);
        break;
      case 3:
      case 6:
        Wifi::turnOff();
        ctx.nav->toast("Wi-Fi off", ToastKind::Ok);
        break;
      case 4: ctx.settings.edit().wifiAuto = !ctx.settings.get().wifiAuto; break;
      case 5:
        ctx.nav->push(std::unique_ptr<Screen>(new TextInputScreen("Device name", ctx.settings.get().hostname, 15, false, [](AppContext& c, bool ok, const char* t) {
          if (!ok || !t[0]) return;
          copyStr(c.settings.edit().hostname, sizeof(c.settings.get().hostname), t);
          c.nav->toast("Name applies at the next connection", ToastKind::Info);
        })));
        return;
    }
    rebuildKeepSelection(ctx);
  }
  const char* hint() const override { return "Passwords are stored unencrypted in flash"; }

 private:
  uint32_t last_ = 0;
};

// ------------------------------------------- Bluetooth -------------------------------------------

class BluetoothSettings : public ListScreen {
 public:
  BluetoothSettings() : ListScreen("Bluetooth") {}

 protected:
  void rebuild(AppContext&) override {
    clear();
    add("Scanner", Ble::running() ? "Running" : "Stopped", -1, kLiDisabled);
    add("Stop scanner and free memory", "", 0, Ble::running() ? 0 : kLiDisabled);
    add("Clear device list", "", 1);
    add("Mode", "Passive scan only", -1, kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    if (at(i).tag == 0) {
      Ble::stop();
      ctx.nav->toast("Bluetooth stopped", ToastKind::Ok);
    } else if (at(i).tag == 1) {
      Ble::clear();
      ctx.nav->toast("List cleared", ToastKind::Ok);
    }
    rebuildKeepSelection(ctx);
  }
  const char* hint() const override { return "NOU never connects to or transmits to devices"; }
};

// ------------------------------------------- date & time -------------------------------------------

class ZoneList : public ListScreen {
 public:
  ZoneList() : ListScreen("Time Zone") {}

 protected:
  void rebuild(AppContext& ctx) override {
    clear();
    for (int i = 0; i < TimeSvc::tzCount(); i++) add(TimeSvc::tzLabel((uint8_t)i), "", i, ctx.settings.get().tz == i ? kLiCheck : 0);
    select(ctx.settings.get().tz);
  }
  void onItem(AppContext& ctx, int i) override {
    ctx.settings.edit().tz = (uint8_t)at(i).tag;
    SettingsApply::network(ctx);
    ctx.nav->toast("Time zone set", ToastKind::Ok);
    ctx.nav->pop();
  }
};

int gManual[5];   // year, month, day, hour, minute

void askManual(AppContext& ctx, int step) {
  static const char* const kNames[5] = {"Year", "Month", "Day", "Hour", "Minute"};
  static const int kMin[5] = {2024, 1, 1, 0, 0};
  static const int kMax[5] = {2099, 12, 31, 23, 59};
  ctx.nav->push(std::unique_ptr<Screen>(new NumberInputScreen(kNames[step], kMin[step], kMax[step], gManual[step], "", [step](AppContext& c, bool ok, int v) {
    if (!ok) return;
    gManual[step] = v;
    if (step < 4) {
      askManual(c, step + 1);
    } else {
      const bool set = TimeSvc::setManual(gManual[0], gManual[1], gManual[2], gManual[3], gManual[4]);
      c.nav->toast(set ? "Clock set" : "Invalid date", set ? ToastKind::Ok : ToastKind::Error);
    }
  })));
}

class DateTimeSettings : public ListScreen {
 public:
  DateTimeSettings() : ListScreen("Date & Time") {}
  bool onTick(AppContext& ctx, uint32_t now) override {
    bool changed = ListScreen::onTick(ctx, now);
    if (now / 1000 != last_) {
      last_ = now / 1000;
      rebuildKeepSelection(ctx);
      changed = true;
    }
    return changed;
  }

 protected:
  void rebuild(AppContext& ctx) override {
    const SettingsData& s = ctx.settings.get();
    struct tm t;
    char b[64] = "not set";
    if (TimeSvc::local(t)) snprintf(b, sizeof(b), "%04d-%02d-%02d %02d:%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);
    clear();
    add("Now", b, -1, kLiDisabled);
    add("Time zone", TimeSvc::tzLabel(s.tz), 0, kLiChevron);
    add("Network time (NTP)", s.ntp ? "On" : "Off", 1);
    add("Sync now", Wifi::connected() ? "" : "needs Wi-Fi", 2, Wifi::connected() ? 0 : kLiDisabled);
    add("Set manually", "", 3, kLiChevron);
  }
  void onItem(AppContext& ctx, int i) override {
    switch (at(i).tag) {
      case 0: ctx.nav->push(std::unique_ptr<Screen>(new ZoneList())); return;
      case 1:
        ctx.settings.edit().ntp = !ctx.settings.get().ntp;
        SettingsApply::network(ctx);
        break;
      case 2:
        TimeSvc::syncNow();
        ctx.nav->toast("Time request sent", ToastKind::Ok);
        break;
      case 3: {
        struct tm t;
        if (TimeSvc::local(t)) {
          gManual[0] = t.tm_year + 1900; gManual[1] = t.tm_mon + 1; gManual[2] = t.tm_mday; gManual[3] = t.tm_hour; gManual[4] = t.tm_min;
        } else {
          gManual[0] = 2026; gManual[1] = 1; gManual[2] = 1; gManual[3] = 12; gManual[4] = 0;
        }
        askManual(ctx, 0);
        return;
      }
    }
    rebuildKeepSelection(ctx);
  }

 private:
  uint32_t last_ = 0;
};

}  // namespace

std::unique_ptr<Screen> makeWifiSettings(AppContext&) { return std::unique_ptr<Screen>(new WifiSettings()); }
std::unique_ptr<Screen> makeBluetoothSettings(AppContext&) { return std::unique_ptr<Screen>(new BluetoothSettings()); }
std::unique_ptr<Screen> makeDateTimeSettings(AppContext&) { return std::unique_ptr<Screen>(new DateTimeSettings()); }
