#pragma once
#include <stdio.h>
#include <stdlib.h>
#include "esp_system.h"
inline esp_err_t esp_sleep_enable_ext0_wakeup(int, int) { return 0; }
[[noreturn]] inline void esp_deep_sleep_start() { printf("[sim] deep sleep\n"); exit(0); }
