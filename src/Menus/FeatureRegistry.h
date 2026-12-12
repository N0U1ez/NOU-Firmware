// Maps menu leaves to their screens. Every leaf in the menu tree has a working screen; if a
// feature is compiled out it simply has no menu entry.
#pragma once
#include <memory>

#include "Core/Screen.h"
#include "Menus/MenuTree.h"

namespace Features {
std::unique_ptr<Screen> create(AppContext& ctx, const MenuNode& leaf);
}  // namespace Features
