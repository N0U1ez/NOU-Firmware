#include "Core/Buses.h"

#include <Wire.h>

#include "Core/Board.h"

namespace Buses {

void beginI2c() {
  static bool started = false;
  if (started) return;
  Wire.begin(Board::kI2cSda, Board::kI2cScl, 400000);
  started = true;
}

}  // namespace Buses
