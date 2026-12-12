// Pushes the stored settings into the live subsystems. Called at start-up and after edits.
#pragma once
#include "Core/AppContext.h"

namespace SettingsApply {
void theme(AppContext& ctx);    // theme + accent (built-in or custom) and the LED colour that follows it
void display(AppContext& ctx);  // brightness, flip
void led(AppContext& ctx);
void sound(AppContext& ctx);
void network(AppContext& ctx);  // time zone, NTP, hostname
void storage(AppContext& ctx);  // preferred volume
void all(AppContext& ctx);
}  // namespace SettingsApply
