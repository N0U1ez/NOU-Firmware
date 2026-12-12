#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeAppStore(AppContext& ctx);
