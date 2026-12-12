// Settings pages. Every page applies its change immediately and persists it.
#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeDisplaySettings(AppContext& ctx);
std::unique_ptr<Screen> makeBrightnessSettings(AppContext& ctx);
std::unique_ptr<Screen> makeThemeSettings(AppContext& ctx);
std::unique_ptr<Screen> makeLedSettings(AppContext& ctx);
std::unique_ptr<Screen> makeSoundSettings(AppContext& ctx);
std::unique_ptr<Screen> makePowerSettings(AppContext& ctx);
std::unique_ptr<Screen> makeDeviceInfo(AppContext& ctx);
std::unique_ptr<Screen> makeWifiSettings(AppContext& ctx);
std::unique_ptr<Screen> makeBluetoothSettings(AppContext& ctx);
std::unique_ptr<Screen> makeDateTimeSettings(AppContext& ctx);
std::unique_ptr<Screen> makeWebSettings(AppContext& ctx);      // implemented with the Web UI
std::unique_ptr<Screen> makePowerMenu(AppContext& ctx);
std::unique_ptr<Screen> makeShutdownDialog(AppContext& ctx);
std::unique_ptr<Screen> makeRestartDialog(AppContext& ctx);
