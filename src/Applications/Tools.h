// Everyday tools: calculator, stopwatch, timer, clock, notes, QR codes, password generator, dice
// and coin, flashlight.
#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeCalculator(AppContext& ctx);
std::unique_ptr<Screen> makeStopwatch(AppContext& ctx);
std::unique_ptr<Screen> makeTimer(AppContext& ctx);
std::unique_ptr<Screen> makeClock(AppContext& ctx);
std::unique_ptr<Screen> makeNotes(AppContext& ctx);
std::unique_ptr<Screen> makeQrTool(AppContext& ctx);
std::unique_ptr<Screen> makePasswordTool(AppContext& ctx);
std::unique_ptr<Screen> makeDiceCoin(AppContext& ctx);
std::unique_ptr<Screen> makeFlashlight(AppContext& ctx);
