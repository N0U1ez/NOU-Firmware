// Data shown in the status bar. Filled by the App; the UI only reads it.
#pragma once
#include <stdint.h>

enum class WifiState : uint8_t { Off, Connecting, Connected };

struct StatusInfo {
  int batteryPercent = -1;           // -1 = unknown (no fuel gauge answered)
  WifiState wifi = WifiState::Off;   // set by the Wireless module (Phase 6)
  bool web = false;                  // Web UI server running
  bool timeValid = false;            // true only after the clock was set (e.g. NTP)
  uint8_t hour = 0;
  uint8_t minute = 0;
};
