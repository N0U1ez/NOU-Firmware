// Optional task watchdog for the Arduino loop task. If the SDK refuses to reconfigure it,
// the loop is simply not watched (never a half-configured 5 s watchdog).
#pragma once
#include <esp_task_wdt.h>
#include <stdint.h>

namespace Watchdog {

inline bool& enabled() {
  static bool on = false;
  return on;
}

inline void begin(uint32_t seconds) {
  if (esp_task_wdt_init(seconds, true) != ESP_OK) return;  // already configured differently
  if (esp_task_wdt_add(NULL) == ESP_OK) enabled() = true;
}

inline void feed() {
  if (enabled()) esp_task_wdt_reset();
}

}  // namespace Watchdog
