#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeNfcDetect(AppContext& ctx);
std::unique_ptr<Screen> makeTagInfo(AppContext& ctx);
std::unique_ptr<Screen> makeTagReader(AppContext& ctx);
