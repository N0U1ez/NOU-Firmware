#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "UI/ListScreen.h"
#include "UI/Screens.h"
#include "Wireless/Ble.h"
#include "Wireless/WirelessScreens.h"

namespace {

char gAddr[18];   // device shown on the detail screen

const char* proximity(int rssi) {
  if (rssi >= -50) return "Very close";
  if (rssi >= -65) return "Near";
  if (rssi >= -80) return "In the room";
  return "Far away";
}

void detailProvider(AppContext&, InfoRows& r) {
  Ble::Dev list[40];
  const int n = Ble::snapshot(list, 40, false);
  for (int i = 0; i < n; i++) {
    if (strcmp(list[i].addr, gAddr) != 0) continue;
    const Ble::Dev& d = list[i];
    r.add("Name", "%s", d.name[0] ? d.name : "(not advertised)");
    r.add("Address", "%s", d.addr);
    if (d.company >= 0) {
      const char* c = Ble::companyName(d.company);
      if (c) r.add("Manufacturer", "%s", c);
      else r.add("Manufacturer", "id 0x%04X", (unsigned)d.company);
    }
    r.add("Signal", "%d dBm", (int)d.rssi);
    r.add("Proximity", "%s", proximity(d.rssi));
    r.add("Advertisements", "%u", (unsigned)d.seen);
    r.add("Last seen", "%lu s ago", (unsigned long)((millis() - d.lastSeen) / 1000));
    return;
  }
  r.add("Device", "no longer in range");
}

class BleList : public ListScreen {
 public:
  BleList(const char* title, bool sorted) : ListScreen(title), sorted_(sorted) {}
  void onEnter(AppContext& ctx) override {
    if (!Ble::start()) ctx.nav->toast("Bluetooth could not start", Widgets::ToastKind::Error);
    ListScreen::onEnter(ctx);
  }
  void onResume(AppContext& ctx) override {
    Ble::start();
    ListScreen::onResume(ctx);
  }
  bool onTick(AppContext& ctx, uint32_t now) override {
    bool changed = ListScreen::onTick(ctx, now);
    if (now - last_ > 900) {
      last_ = now;
      rebuildKeepSelection(ctx);
      changed = true;
    }
    return changed;
  }
  bool keepAwake() const override { return true; }
  ~BleList() override { Ble::stop(); }   // free the radio and ~50 KB of RAM whenever the screen goes away

 protected:
  void rebuild(AppContext&) override {
    clear();
    Ble::Dev list[40];
    const int n = Ble::snapshot(list, 40, sorted_);
    char b[32];
    snprintf(b, sizeof(b), "%d device%s", n, n == 1 ? "" : "s");
    add(b, Ble::running() ? "scanning" : "stopped", -2, kLiHeader);
    add("Clear list", "", -1);
    for (int i = 0; i < n; i++) {
      char label[40], v[16];
      if (list[i].name[0]) copyStr(label, sizeof(label), list[i].name);
      else if (list[i].company >= 0 && Ble::companyName(list[i].company)) snprintf(label, sizeof(label), "%s device", Ble::companyName(list[i].company));
      else snprintf(label, sizeof(label), "%s", list[i].addr);
      snprintf(v, sizeof(v), "%d dBm", (int)list[i].rssi);
      add(label, v, i);
    }
    for (int i = 0; i < n; i++) copyStr(addrs_[i], sizeof(addrs_[i]), list[i].addr);
  }
  void onItem(AppContext& ctx, int i) override {
    if (at(i).tag == -1) {
      Ble::clear();
      rebuildKeepSelection(ctx);
      return;
    }
    copyStr(gAddr, sizeof(gAddr), addrs_[(int)at(i).tag]);
    ctx.nav->push(std::unique_ptr<Screen>(new InfoScreen("Device", detailProvider, 800)));
  }
  const char* hint() const override { return "Passive scan: listens only"; }

 private:
  bool sorted_;
  uint32_t last_ = 0;
  char addrs_[40][18];
};

}  // namespace

std::unique_ptr<Screen> makeBleScanner(AppContext&) { return std::unique_ptr<Screen>(new BleList("BLE Scanner", false)); }
std::unique_ptr<Screen> makeBleDevices(AppContext&) { return std::unique_ptr<Screen>(new BleList("Bluetooth Devices", true)); }
