#include "Applications/SystemInfoApp.h"

#include <Arduino.h>
#include <esp_system.h>

#include "Core/Power.h"
#include "Display/Display.h"
#include "UI/Screens.h"

namespace {

const char* resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "Power on";
    case ESP_RST_EXT:       return "External pin";
    case ESP_RST_SW:        return "Software restart";
    case ESP_RST_PANIC:     return "Crash (panic)";
    case ESP_RST_INT_WDT:   return "Interrupt watchdog";
    case ESP_RST_TASK_WDT:  return "Task watchdog";
    case ESP_RST_WDT:       return "Watchdog";
    case ESP_RST_DEEPSLEEP: return "Deep sleep";
    case ESP_RST_BROWNOUT:  return "Brown-out";
    default:                return "Unknown";
  }
}

void provide(AppContext& ctx, InfoRows& r) {
  const unsigned long up = millis() / 1000UL;
  r.add("Uptime", "%lu:%02lu:%02lu", up / 3600UL, (up / 60UL) % 60UL, up % 60UL);
  r.add("Heap free", "%u KB", (unsigned)(ESP.getFreeHeap() / 1024));
  r.add("Heap lowest", "%u KB", (unsigned)(ESP.getMinFreeHeap() / 1024));
  r.add("Largest block", "%u KB", (unsigned)(ESP.getMaxAllocHeap() / 1024));
  if (ESP.getPsramSize() > 0) {
    r.add("PSRAM free", "%u / %u KB", (unsigned)(ESP.getFreePsram() / 1024),
          (unsigned)(ESP.getPsramSize() / 1024));
  } else {
    r.add("PSRAM", "not detected");
  }
  r.add("CPU", "%u MHz", (unsigned)ESP.getCpuFreqMHz());
  if (ctx.display.buffered()) {
    r.add("Back buffer", "%u KB in %s", (unsigned)(ctx.display.bufferBytes() / 1024),
          ctx.display.bufferInPsram() ? "PSRAM" : "internal RAM");
  } else {
    r.add("Back buffer", "none (direct draw)");
  }
  if (ctx.power.gaugePresent() && ctx.power.percent() >= 0) {
    if (ctx.power.millivolts() > 0) {
      r.add("Battery", "%d%%  %d mV", ctx.power.percent(), ctx.power.millivolts());
    } else {
      r.add("Battery", "%d%%", ctx.power.percent());
    }
  } else {
    r.add("Battery", "fuel gauge not answering");
  }
  r.add("Last reset", "%s", resetReasonText());
}

}  // namespace

std::unique_ptr<Screen> makeSystemInfo(AppContext&) {
  return std::unique_ptr<Screen>(new InfoScreen("System Information", provide, 1000));
}
