// File manager for the SD card and the internal flash: browse, view, copy, move, rename, delete.
#pragma once
#include <memory>

#include "Core/Screen.h"

std::unique_ptr<Screen> makeFileBrowser(AppContext& ctx);   // volume chooser, then folders
std::unique_ptr<Screen> makeStorageInfo(AppContext& ctx);   // space, mount / unmount, erase flash
