// Simulated BLE scan: fake advertisers re-announced by hostsim::bleTick() with jittering RSSI.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "Arduino.h"
class NimBLEAddress {
 public:
  explicit NimBLEAddress(const std::string& s = "") : s_(s) {}
  std::string toString() const { return s_; }
 private:
  std::string s_;
};
class NimBLEAdvertisedDevice {
 public:
  NimBLEAddress getAddress() const { return NimBLEAddress(addr); }
  bool haveName() const { return !name.empty(); }
  std::string getName() const { return name; }
  int getRSSI() const { return rssi; }
  bool haveManufacturerData() const { return !mfg.empty(); }
  std::string getManufacturerData() const { return mfg; }
  std::string addr, name, mfg;
  int rssi = -70;
};
class NimBLEAdvertisedDeviceCallbacks {
 public:
  virtual ~NimBLEAdvertisedDeviceCallbacks() {}
  virtual void onResult(NimBLEAdvertisedDevice*) {}
};
class NimBLEScanResults {};
namespace hostsim { inline NimBLEAdvertisedDeviceCallbacks* bleCb = nullptr; inline bool bleOn = false; }
class NimBLEScan {
 public:
  void setAdvertisedDeviceCallbacks(NimBLEAdvertisedDeviceCallbacks* cb, bool = false) { hostsim::bleCb = cb; }
  void setActiveScan(bool) {}
  void setInterval(uint16_t) {}
  void setWindow(uint16_t) {}
  bool start(uint32_t, void (*)(NimBLEScanResults), bool = false) { hostsim::bleOn = true; return true; }
  bool stop() { hostsim::bleOn = false; return true; }
  void clearResults() {}
};
class NimBLEDevice {
 public:
  static void init(const char*) {}
  static NimBLEScan* getScan() { static NimBLEScan s; return &s; }
  static void deinit(bool = false) { hostsim::bleOn = false; }
};
namespace hostsim {
inline void bleTick() {
  if (!bleOn || !bleCb) return;
  struct F { const char* a; const char* n; uint16_t c; int r; };
  static const F f[] = {{"4c:11:22:33:44:55", "", 0x004C, -62}, {"d8:3a:dd:01:02:03", "Mi Band 7", 0x038F, -71}, {"c4:5b:be:aa:bb:cc", "JBL Flip 6", 0x0057, -58},
                        {"00:1a:7d:da:71:13", "ESP32-Sensor", 0x02E5, -80}, {"ac:67:b2:10:20:30", "", 0, -90}, {"f4:12:fa:55:66:77", "Galaxy Buds", 0x0075, -66}};
  for (const F& x : f) {
    NimBLEAdvertisedDevice d; d.addr = x.a; d.name = x.n; d.rssi = x.r + (int)((millis() / 400 + x.r) % 7) - 3;
    if (x.c) { d.mfg.push_back((char)(x.c & 0xFF)); d.mfg.push_back((char)(x.c >> 8)); d.mfg.push_back(1); }
    bleCb->onResult(&d);
  }
}
}  // namespace hostsim
