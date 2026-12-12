#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeWebTransfer(AppContext& ctx);   // File Manager > Web Transfer
// makeWebSettings() is declared in Settings/SettingsScreens.h
