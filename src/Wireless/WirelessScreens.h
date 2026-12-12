// Screens of the Wireless menu (Wi-Fi analyser, networks, signal monitor, BLE, network tools).
#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeWifiAnalyzer(AppContext& ctx);
std::unique_ptr<Screen> makeWifiNetworks(AppContext& ctx);
std::unique_ptr<Screen> makeSignalMonitor(AppContext& ctx);
std::unique_ptr<Screen> makeBleScanner(AppContext& ctx);
std::unique_ptr<Screen> makeBleDevices(AppContext& ctx);
std::unique_ptr<Screen> makeNetworkInfo(AppContext& ctx);
std::unique_ptr<Screen> makeNetworkTools(AppContext& ctx);

// Used by Settings > Wi-Fi: scan, choose a network, type the password, connect, remember it.
std::unique_ptr<Screen> makeWifiConnectFlow(AppContext& ctx);
