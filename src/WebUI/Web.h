// Web UI: file transfer and a few device controls from a browser on the same network (or on the
// device's own hotspot). Protected by a PIN shown on the device; plain HTTP, so use it on
// networks you trust. Nothing in here reaches the internet.
#pragma once
#include <stdint.h>

#include "Core/AppContext.h"

namespace Web {

void setContext(AppContext* ctx);
bool start();                     // joins nothing by itself: uses the current Wi-Fi, else starts the hotspot
void stop();
bool running();
void tick(uint32_t nowMs);        // serve pending requests (call every loop while running)
bool recentlyActive(uint32_t nowMs, uint32_t withinMs);
const char* url();                // "http://192.168.1.47/"
const char* pin();                // 6 digits, new at every start
void newPin();
bool onHotspot();                 // serving on the device's own access point

}  // namespace Web
