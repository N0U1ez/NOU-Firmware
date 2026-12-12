#include "Wireless/Wifi.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include <stdio.h>
#include <string.h>

#include "Core/Log.h"
#include "Core/Util.h"
#include "Settings/Settings.h"

namespace Wifi {
namespace {

constexpr int kMaxAps = 24;
constexpr int kMaxSaved = 8;
constexpr uint32_t kConnectTimeoutMs = 15000;

Ap gAps[kMaxAps];
int gApCount = 0;
bool gScanning = false;
bool gScanDone = false;

State gState = State::Off;
char gSsid[33] = "";
char gPending[33] = "";
char gPendingPass[65] = "";
bool gPendingSave = false;
uint32_t gDeadline = 0;
uint32_t gLostSince = 0;
char gError[40] = "";
char gHost[16] = "nou";

bool gAutoPending = false;    // join a saved network once a scan found one
bool gAutoScanning = false;

bool gHotspot = false;
char gApSsid[16] = "";
char gApPass[16] = "";

char gIpBuf[16], gGwBuf[16], gMaskBuf[16], gDnsBuf[16], gMacBuf[20], gApIpBuf[16];

Preferences gPrefs;
bool gPrefsOk = false;

bool prefs() {
  if (!gPrefsOk) gPrefsOk = gPrefs.begin("nouwifi", false);
  return gPrefsOk;
}

void ipText(char* out, const IPAddress& ip) { copyStr(out, 16, ip.toString().c_str()); }

void collectScan(int n) {
  gApCount = 0;
  for (int i = 0; i < n && gApCount < kMaxAps; i++) {
    Ap& a = gAps[gApCount++];
    copyStr(a.ssid, sizeof(a.ssid), WiFi.SSID((uint8_t)i).c_str());
    copyStr(a.bssid, sizeof(a.bssid), WiFi.BSSIDstr((uint8_t)i).c_str());
    a.rssi = (int8_t)clampi(WiFi.RSSI((uint8_t)i), -127, 0);
    a.channel = (uint8_t)WiFi.channel((uint8_t)i);
    a.auth = (uint8_t)WiFi.encryptionType((uint8_t)i);
  }
  for (int i = 1; i < gApCount; i++) {   // insertion sort, strongest first
    const Ap key = gAps[i];
    int j = i - 1;
    while (j >= 0 && gAps[j].rssi < key.rssi) { gAps[j + 1] = gAps[j]; j--; }
    gAps[j + 1] = key;
  }
  WiFi.scanDelete();
}

void saveNetwork(const char* ssidName, const char* pass) {
  if (!prefs() || !ssidName[0]) return;
  int n = (int)gPrefs.getUChar("n", 0);
  int at = -1;
  for (int i = 0; i < n; i++) {
    char k[16];
    snprintf(k, sizeof(k), "s%d", i);
    if (gPrefs.getString(k, "") == ssidName) { at = i; break; }
  }
  if (at < 0) {
    if (n >= kMaxSaved) n = kMaxSaved - 1;   // overwrite the last slot when full
    at = n;
    n = n + 1 > kMaxSaved ? kMaxSaved : n + 1;
    gPrefs.putUChar("n", (uint8_t)n);
  }
  char ks[16], kp[16];
  snprintf(ks, sizeof(ks), "s%d", at);
  snprintf(kp, sizeof(kp), "p%d", at);
  gPrefs.putString(ks, ssidName);
  gPrefs.putString(kp, pass ? pass : "");
}

void failed(const char* why) {
  copyStr(gError, sizeof(gError), why);
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
  gState = gHotspot ? State::Hotspot : State::Off;
  gSsid[0] = '\0';
  LOGW("wifi", "connect failed: %s", why);
}

void startJoin(const char* ssidName, const char* pass) {
  WiFi.setHostname(gHost);   // must precede mode(): it is applied when the station starts
  WiFi.mode(gHotspot ? WIFI_AP_STA : WIFI_STA);
  WiFi.begin(ssidName, pass);
  copyStr(gPending, sizeof(gPending), ssidName);
  gDeadline = millis() + kConnectTimeoutMs;
  gState = State::Connecting;
  gError[0] = '\0';
}

}  // namespace

void begin(const SettingsData& s, bool autoConnect) {
  copyStr(gHost, sizeof(gHost), s.hostname);
  gAutoPending = autoConnect && savedCount() > 0;
}

State state() { return gState; }
bool connected() { return gState == State::Connected; }

const char* authName(uint8_t a) {
  switch (a) {
    case WIFI_AUTH_OPEN: return "Open";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-Ent";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    default: return "Other";
  }
}

bool isOpen(const Ap& a) { return a.auth == WIFI_AUTH_OPEN; }

bool startScan() {
  if (gScanning) return true;
  if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
  else if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);
  // passive scan: only listen for beacons, 300 ms per channel
  const int r = WiFi.scanNetworks(true, true, true, 300, 0);
  if (r == WIFI_SCAN_FAILED) return false;
  gScanning = true;
  gScanDone = false;
  return true;
}

bool scanning() { return gScanning; }
bool scanDone() { return gScanDone; }
int apCount() { return gApCount; }
const Ap& ap(int i) { return gAps[clampi(i, 0, kMaxAps - 1)]; }

bool join(const char* ssidName, const char* pass, bool save) {
  if (!ssidName || !ssidName[0] || strlen(ssidName) > 32 || (pass && strlen(pass) > 64)) return false;
  copyStr(gPendingPass, sizeof(gPendingPass), pass ? pass : "");
  gPendingSave = save;
  startJoin(ssidName, gPendingPass);
  return true;
}

bool connectSaved() {
  if (savedCount() == 0) return false;
  gAutoPending = true;
  gAutoScanning = false;
  gScanDone = false;
  return true;
}

const char* lastError() { return gError; }
const char* ssid() { return gSsid; }
int rssi() { return gState == State::Connected ? WiFi.RSSI() : 0; }
int channel() { return gState == State::Connected ? WiFi.channel() : 0; }

const char* localIp() { ipText(gIpBuf, WiFi.localIP()); return gIpBuf; }
const char* gatewayIp() { ipText(gGwBuf, WiFi.gatewayIP()); return gGwBuf; }
const char* subnetMask() { ipText(gMaskBuf, WiFi.subnetMask()); return gMaskBuf; }
const char* dnsIp() { ipText(gDnsBuf, WiFi.dnsIP()); return gDnsBuf; }
const char* mac() { copyStr(gMacBuf, sizeof(gMacBuf), WiFi.macAddress().c_str()); return gMacBuf; }

int savedCount() { return prefs() ? (int)gPrefs.getUChar("n", 0) : 0; }

const char* savedSsid(int i) {
  static char buf[33];
  buf[0] = '\0';
  if (!prefs() || i < 0 || i >= savedCount()) return buf;
  char k[16];
  snprintf(k, sizeof(k), "s%d", i);
  copyStr(buf, sizeof(buf), gPrefs.getString(k, "").c_str());
  return buf;
}

bool forget(int i) {
  const int n = savedCount();
  if (!prefs() || i < 0 || i >= n) return false;
  for (int j = i; j + 1 < n; j++) {
    char ks[16], kp[16], ks2[16], kp2[16];
    snprintf(ks, sizeof(ks), "s%d", j);
    snprintf(kp, sizeof(kp), "p%d", j);
    snprintf(ks2, sizeof(ks2), "s%d", j + 1);
    snprintf(kp2, sizeof(kp2), "p%d", j + 1);
    gPrefs.putString(ks, gPrefs.getString(ks2, "").c_str());
    gPrefs.putString(kp, gPrefs.getString(kp2, "").c_str());
  }
  gPrefs.putUChar("n", (uint8_t)(n - 1));
  return true;
}

void forgetAll() {
  if (prefs()) gPrefs.clear();
}

void turnOff() {
  stopHotspot();
  WiFi.scanDelete();
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
  gScanning = false;
  gState = State::Off;
  gSsid[0] = '\0';
}

bool startHotspot() {
  if (gHotspot) return true;
  static const char kAlpha[] = "abcdefghjkmnpqrstuvwxyz23456789";
  uint8_t m[6];
  esp_read_mac(m, ESP_MAC_WIFI_SOFTAP);
  snprintf(gApSsid, sizeof(gApSsid), "NOU-%02X%02X", m[4], m[5]);
  for (int i = 0; i < 10; i++) gApPass[i] = kAlpha[esp_random() % (sizeof(kAlpha) - 1)];
  gApPass[10] = '\0';
  WiFi.mode(gState == State::Connected || gState == State::Connecting ? WIFI_AP_STA : WIFI_AP);
  if (!WiFi.softAP(gApSsid, gApPass, 1, 0, 2)) return false;
  gHotspot = true;
  if (gState == State::Off) gState = State::Hotspot;
  return true;
}

void stopHotspot() {
  if (!gHotspot) return;
  WiFi.softAPdisconnect(true);
  gHotspot = false;
  if (gState == State::Hotspot) {
    gState = State::Off;
    WiFi.mode(WIFI_OFF);
  } else if (WiFi.getMode() == WIFI_AP_STA) {
    WiFi.mode(WIFI_STA);
  }
}

bool hotspotActive() { return gHotspot; }
const char* hotspotSsid() { return gApSsid; }
const char* hotspotPass() { return gApPass; }
const char* hotspotIp() { ipText(gApIpBuf, WiFi.softAPIP()); return gApIpBuf; }

void tick(uint32_t now) {
  // scan completion
  if (gScanning) {
    const int n = WiFi.scanComplete();
    if (n >= 0) {
      collectScan(n);
      gScanning = false;
      gScanDone = true;
    } else if (n == WIFI_SCAN_FAILED) {
      gScanning = false;
    }
  }
  // automatic join of a saved network: scan, then pick the strongest known one
  if (gAutoPending && gState == State::Off && !gScanning) {
    if (!gAutoScanning) {
      gAutoScanning = startScan();
      if (!gAutoScanning) gAutoPending = false;
    } else if (gScanDone) {
      gAutoPending = false;
      gAutoScanning = false;
      for (int i = 0; i < gApCount; i++) {
        for (int s = 0; s < savedCount(); s++) {
          if (strcmp(gAps[i].ssid, savedSsid(s)) != 0) continue;
          char kp[16];
          snprintf(kp, sizeof(kp), "p%d", s);
          copyStr(gPendingPass, sizeof(gPendingPass), gPrefs.getString(kp, "").c_str());
          gPendingSave = false;
          startJoin(gAps[i].ssid, gPendingPass);
          return;
        }
      }
      WiFi.mode(WIFI_OFF);   // nothing known in range: do not keep the radio on
    }
  }
  // connection progress
  if (gState == State::Connecting) {
    const wl_status_t st = WiFi.status();
    if (st == WL_CONNECTED) {
      gState = State::Connected;
      copyStr(gSsid, sizeof(gSsid), gPending);
      if (gPendingSave) saveNetwork(gPending, gPendingPass);
      gPendingPass[0] = '\0';
      gLostSince = 0;
      LOGI("wifi", "connected to %s", gSsid);
    } else if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL) {
      failed(st == WL_NO_SSID_AVAIL ? "Network not found" : "Wrong password?");
    } else if ((int32_t)(now - gDeadline) >= 0) {
      failed("Timed out");
    }
  } else if (gState == State::Connected) {
    if (WiFi.status() != WL_CONNECTED) {
      if (gLostSince == 0) gLostSince = now;
      if (now - gLostSince > 6000) {
        gState = gHotspot ? State::Hotspot : State::Off;
        gSsid[0] = '\0';
        copyStr(gError, sizeof(gError), "Connection lost");
      }
    } else {
      gLostSince = 0;
    }
  }
}

}  // namespace Wifi
