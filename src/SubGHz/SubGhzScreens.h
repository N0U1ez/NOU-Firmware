// Screens of the Sub-GHz menu. Everything here only listens: there is no transmit function.
#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeCc1101Info(AppContext& ctx);
std::unique_ptr<Screen> makeFrequencyViewer(AppContext& ctx);
std::unique_ptr<Screen> makeSignalStrength(AppContext& ctx);
std::unique_ptr<Screen> makeSpectrum(AppContext& ctx);
std::unique_ptr<Screen> makeReceiveMode(AppContext& ctx);
