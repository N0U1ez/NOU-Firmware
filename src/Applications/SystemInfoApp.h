// Applications -> System Information: live heap, PSRAM, uptime, battery, display buffer.
#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeSystemInfo(AppContext& ctx);
