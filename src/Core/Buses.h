// Shared bus bring-up. Each call is idempotent so independent modules can use it.
#pragma once

namespace Buses {
// Starts the I2C bus on the T-Embed pins (SDA 8 / SCL 18, 400 kHz).
void beginI2c();
}  // namespace Buses
