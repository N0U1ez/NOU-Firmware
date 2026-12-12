#pragma once
#include <memory>
#include <stdint.h>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeIrReceiver(AppContext& ctx);
std::unique_ptr<Screen> makeIrCodeViewer(AppContext& ctx);
std::unique_ptr<Screen> makeIrRemotes(AppContext& ctx);
std::unique_ptr<Screen> makeIrProtocols(AppContext& ctx);
std::unique_ptr<Screen> makeIrRemoteFile(uint8_t vol, const char* path);   // signals of one .ir file
