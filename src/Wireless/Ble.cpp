#include "Wireless/Ble.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <string.h>

#include "Core/Util.h"

namespace Ble {
namespace {

constexpr int kMax = 40;
Dev gDevs[kMax];
int gCount = 0;
bool gRunning = false;
bool gInit = false;
portMUX_TYPE gMux = portMUX_INITIALIZER_UNLOCKED;

class ScanCb : public NimBLEAdvertisedDeviceCallbacks {
 public:
  void onResult(NimBLEAdvertisedDevice* d) override {
    Dev tmp;
    memset(&tmp, 0, sizeof(tmp));
    copyStr(tmp.addr, sizeof(tmp.addr), d->getAddress().toString().c_str());
    if (d->haveName()) copyStr(tmp.name, sizeof(tmp.name), d->getName().c_str());
    tmp.rssi = (int8_t)clampi(d->getRSSI(), -127, 0);
    tmp.company = -1;
    if (d->haveManufacturerData()) {
      const std::string m = d->getManufacturerData();
      if (m.size() >= 2) tmp.company = (int32_t)((uint8_t)m[0] | ((uint8_t)m[1] << 8));
    }
    tmp.lastSeen = millis();
    portENTER_CRITICAL(&gMux);
    int at = -1;
    for (int i = 0; i < gCount; i++) {
      if (!strcmp(gDevs[i].addr, tmp.addr)) { at = i; break; }
    }
    if (at >= 0) {
      Dev& e = gDevs[at];
      e.rssi = tmp.rssi;
      e.lastSeen = tmp.lastSeen;
      if (e.seen < 65535) e.seen++;
      if (tmp.name[0]) copyStr(e.name, sizeof(e.name), tmp.name);
      if (tmp.company >= 0) e.company = tmp.company;
    } else if (gCount < kMax) {
      tmp.seen = 1;
      gDevs[gCount++] = tmp;
    }
    portEXIT_CRITICAL(&gMux);
  }
};
ScanCb gCb;

}  // namespace

bool start() {
  if (gRunning) return true;
  if (!gInit) {
    NimBLEDevice::init("");
    gInit = true;
  }
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&gCb, true);
  scan->setActiveScan(false);   // passive: no scan requests are sent
  scan->setInterval(100);
  scan->setWindow(99);
  gRunning = scan->start(0, nullptr, false);
  return gRunning;
}

void stop() {
  if (gInit) {
    NimBLEDevice::getScan()->stop();
    NimBLEDevice::deinit(true);
    gInit = false;
  }
  gRunning = false;
}

bool running() { return gRunning; }

void clear() {
  portENTER_CRITICAL(&gMux);
  gCount = 0;
  portEXIT_CRITICAL(&gMux);
}

int snapshot(Dev* out, int maxCount, bool sortBySignal) {
  portENTER_CRITICAL(&gMux);
  const int n = gCount < maxCount ? gCount : maxCount;
  for (int i = 0; i < n; i++) out[i] = gDevs[i];
  portEXIT_CRITICAL(&gMux);
  if (sortBySignal) {
    for (int i = 1; i < n; i++) {
      const Dev key = out[i];
      int j = i - 1;
      while (j >= 0 && out[j].rssi < key.rssi) { out[j + 1] = out[j]; j--; }
      out[j + 1] = key;
    }
  }
  return n;
}

const char* companyName(int32_t id) {
  switch (id) {
    case 0x0002: return "Intel";
    case 0x0006: return "Microsoft";
    case 0x0057: return "Harman (JBL)";
    case 0x0059: return "Nordic Semi";
    case 0x004C: return "Apple";
    case 0x0075: return "Samsung";
    case 0x0087: return "Garmin";
    case 0x009E: return "Bose";
    case 0x00E0: return "Google";
    case 0x012D: return "Sony";
    case 0x027D: return "Huawei";
    case 0x02E5: return "Espressif";
    case 0x038F: return "Xiaomi";
    default: return nullptr;
  }
}

}  // namespace Ble
