// Wi-Fi service: passive scanning, station connection with saved networks, and a hotspot.
// Scanning is passive (listens for beacons, sends no probe requests). Nothing here deauthenticates,
// injects or captures anything.
#pragma once
#include <stdint.h>

struct SettingsData;

namespace Wifi {

enum class State : uint8_t { Off, Connecting, Connected, Hotspot };

struct Ap {
  char ssid[33];
  char bssid[18];
  int8_t rssi;
  uint8_t channel;
  uint8_t auth;      // wifi_auth_mode_t
};

void begin(const SettingsData& s, bool autoConnect);
void tick(uint32_t nowMs);
State state();
bool connected();                  // joined a network as a station
void turnOff();                    // radio off, hotspot off

// ---- scanning ------------------------------------------------------------------------------
bool startScan();                  // asynchronous, returns false when it could not start
bool scanning();
bool scanDone();                   // true once a finished scan is available (until startScan)
int apCount();
const Ap& ap(int i);               // sorted by signal, strongest first
const char* authName(uint8_t auth);
bool isOpen(const Ap& a);

// ---- station -------------------------------------------------------------------------------
bool join(const char* ssid, const char* pass, bool save);   // non-blocking; watch state()
bool connectSaved();               // scan and join the strongest saved network (non-blocking)
const char* lastError();           // text of the last failed attempt ("" if none)
const char* ssid();                // connected network name
int rssi();
const char* localIp();
const char* gatewayIp();
const char* subnetMask();
const char* dnsIp();
const char* mac();
int channel();

int savedCount();
const char* savedSsid(int i);
bool forget(int i);
void forgetAll();

// ---- hotspot (for the Web UI when no network is available) -------------------------------------
bool startHotspot();               // random WPA2 password, shown on screen / as QR code
void stopHotspot();
bool hotspotActive();
const char* hotspotSsid();
const char* hotspotPass();
const char* hotspotIp();

}  // namespace Wifi
