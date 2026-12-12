// About NOU: firmware version, hardware information, developer, credits.
#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeAboutVersion(AppContext& ctx);
std::unique_ptr<Screen> makeAboutHardware(AppContext& ctx);
std::unique_ptr<Screen> makeAboutDeveloper(AppContext& ctx);
std::unique_ptr<Screen> makeAboutCredits(AppContext& ctx);
