// Application life cycle: boot sequence and the cooperative main loop.
#pragma once
#include "Core/AppContext.h"
#include "Core/Input.h"

class ScreenManager;

namespace App {
void begin();
void loop();

// Test hooks (host simulator): feed a navigation event as if it came from the encoder,
// and reach the screen manager (e.g. to raise a toast).
void injectKey(Key key);
ScreenManager& navigator();
AppContext& context();
}  // namespace App
