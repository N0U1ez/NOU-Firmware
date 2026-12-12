#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "Arduino.h"
#include "esp_system.h"
enum wl_status_t { WL_IDLE_STATUS = 0, WL_NO_SSID_AVAIL = 1, WL_SCAN_COMPLETED = 2, WL_CONNECTED = 3, WL_CONNECT_FAILED = 4, WL_CONNECTION_LOST = 5, WL_DISCONNECTED = 6 };
enum wifi_mode_t { WIFI_OFF = 0, WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3 };
enum wifi_auth_mode_t { WIFI_AUTH_OPEN = 0, WIFI_AUTH_WEP, WIFI_AUTH_WPA_PSK, WIFI_AUTH_WPA2_PSK, WIFI_AUTH_WPA_WPA2_PSK, WIFI_AUTH_WPA2_ENTERPRISE, WIFI_AUTH_WPA3_PSK, WIFI_AUTH_WPA2_WPA3_PSK, WIFI_AUTH_WAPI_PSK };
enum wifi_power_t { WIFI_POWER_19_5dBm = 78, WIFI_POWER_13dBm = 52, WIFI_POWER_8_5dBm = 34 };
#define WIFI_SCAN_RUNNING (-1)
#define WIFI_SCAN_FAILED (-2)
class WiFiClass {
 public:
  wifi_mode_t getMode() { return mode_; }
  bool mode(wifi_mode_t m) { mode_ = m; return true; }
  bool setHostname(const char*) { return true; }
  bool setTxPower(wifi_power_t) { return true; }
  int16_t scanNetworks(bool, bool, bool, uint32_t, uint8_t) { scanAt_ = millis(); scanning_ = true; return WIFI_SCAN_RUNNING; }
  int16_t scanComplete() { if (!scanning_) return WIFI_SCAN_FAILED; if (millis() - scanAt_ < 400) return WIFI_SCAN_RUNNING; scanning_ = false; return kN; }
  void scanDelete() { scanning_ = false; }
  String SSID(uint8_t i) { return String(kNets[i % kN].ssid); }
  String BSSIDstr(uint8_t i) { char b[20]; snprintf(b, sizeof b, "A4:2B:B0:%02X:%02X:%02X", i * 7, i * 13, i * 29); return String(b); }
  int32_t RSSI(uint8_t i) { return kNets[i % kN].rssi + (int)((millis() / 700 + i) % 5) - 2; }
  int32_t channel(uint8_t i) { return kNets[i % kN].ch; }
  wifi_auth_mode_t encryptionType(uint8_t i) { return kNets[i % kN].auth; }
  bool begin(const char* ssid, const char* pass = nullptr) { cur_ = ssid; pass_ = pass ? pass : ""; beginAt_ = millis(); connecting_ = true; connected_ = false; return true; }
  bool disconnect(bool = false, bool = false) { connected_ = connecting_ = false; return true; }
  wl_status_t status() {
    if (connecting_ && millis() - beginAt_ > 1200) {
      connecting_ = false;
      if (cur_ == "FAIL" || pass_ == "wrong") return WL_CONNECT_FAILED;
      connected_ = true;
    }
    return connected_ ? WL_CONNECTED : WL_DISCONNECTED;
  }
  String SSID() { return String(cur_.c_str()); }
  int32_t RSSI() { return -58; }
  int32_t channel() { return 6; }
  IPAddress localIP() { return IPAddress(192, 168, 1, 47); }
  IPAddress gatewayIP() { return IPAddress(192, 168, 1, 1); }
  IPAddress subnetMask() { return IPAddress(255, 255, 255, 0); }
  IPAddress dnsIP() { return IPAddress(1, 1, 1, 1); }
  String macAddress() { return String("34:85:18:AB:CD:EF"); }
  bool softAP(const char*, const char*, int = 1, int = 0, int = 4) { mode_ = mode_ == WIFI_STA ? WIFI_AP_STA : WIFI_AP; return true; }
  bool softAPdisconnect(bool = false) { return true; }
  IPAddress softAPIP() { return IPAddress(192, 168, 4, 1); }
  int hostByName(const char*, IPAddress& ip) { ip = IPAddress(93, 184, 216, 34); return 1; }
 private:
  struct N { const char* ssid; int rssi; int ch; wifi_auth_mode_t auth; };
  static constexpr int kN = 8;
  static inline const N kNets[kN] = {{"HomeNet-5G", -42, 1, WIFI_AUTH_WPA2_PSK}, {"Cafe Guest", -55, 6, WIFI_AUTH_OPEN}, {"TP-Link_9A21", -61, 6, WIFI_AUTH_WPA2_PSK},
                                     {"Office", -67, 11, WIFI_AUTH_WPA2_WPA3_PSK}, {"Neighbour", -74, 11, WIFI_AUTH_WPA_WPA2_PSK}, {"IoT-Cam", -79, 3, WIFI_AUTH_WPA2_PSK},
                                     {"", -83, 9, WIFI_AUTH_WPA2_PSK}, {"Library", -88, 1, WIFI_AUTH_WPA2_PSK}};
  wifi_mode_t mode_ = WIFI_OFF;
  uint32_t scanAt_ = 0, beginAt_ = 0;
  bool scanning_ = false, connecting_ = false, connected_ = false;
  std::string cur_, pass_;
};
inline WiFiClass WiFi;
class WiFiClient {
 public:
  bool connect(const char*, uint16_t, int32_t = 0) { return true; }
  void stop() {}
};
