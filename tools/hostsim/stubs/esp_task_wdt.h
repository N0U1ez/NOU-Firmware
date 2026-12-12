#pragma once
#include <stdint.h>
#include "esp_system.h"
typedef void* TaskHandle_t;
inline esp_err_t esp_task_wdt_init(uint32_t, bool) { return 0; }
inline esp_err_t esp_task_wdt_add(TaskHandle_t) { return 0; }
inline esp_err_t esp_task_wdt_reset() { return 0; }
