#include "Core/Boot.h"

#include <Arduino.h>
#include <esp_attr.h>
#include <esp_system.h>

namespace {
constexpr uint32_t kMagic = 0x4E4F5531;  // "NOU1"
constexpr uint32_t kStableAfterMs = 10000;

RTC_NOINIT_ATTR uint32_t gMagic;
RTC_NOINIT_ATTR uint8_t gCrashes;

bool gSafe = false;
bool gRecovered = false;
bool gStableMarked = false;
esp_reset_reason_t gReason = ESP_RST_UNKNOWN;
}  // namespace

namespace Boot {

void begin() {
  gReason = esp_reset_reason();
  const bool abnormal = gReason == ESP_RST_PANIC || gReason == ESP_RST_INT_WDT ||
                        gReason == ESP_RST_TASK_WDT || gReason == ESP_RST_WDT ||
                        gReason == ESP_RST_BROWNOUT;
  if (gMagic != kMagic || gReason == ESP_RST_POWERON) {  // RTC memory not trustworthy yet
    gMagic = kMagic;
    gCrashes = 0;
  }
  if (abnormal) {
    if (gCrashes < 200) gCrashes++;
    gRecovered = true;
  } else {
    gCrashes = 0;
  }
  gSafe = gCrashes >= 2;
}

bool safeMode() { return gSafe; }
void requestSafeMode() { gSafe = true; }
bool recoveredFromCrash() { return gRecovered; }
uint8_t crashCount() { return gCrashes; }

const char* resetReasonText() {
  switch (gReason) {
    case ESP_RST_POWERON:   return "Power on";
    case ESP_RST_EXT:       return "External pin";
    case ESP_RST_SW:        return "Software restart";
    case ESP_RST_PANIC:     return "Crash (panic)";
    case ESP_RST_INT_WDT:   return "Interrupt watchdog";
    case ESP_RST_TASK_WDT:  return "Task watchdog";
    case ESP_RST_WDT:       return "Watchdog";
    case ESP_RST_DEEPSLEEP: return "Wake from sleep";
    case ESP_RST_BROWNOUT:  return "Brown-out (low power)";
    default:                return "Unknown";
  }
}

void tick(uint32_t nowMs) {
  if (!gStableMarked && nowMs >= kStableAfterMs) {
    gStableMarked = true;
    gCrashes = 0;
  }
}

}  // namespace Boot
