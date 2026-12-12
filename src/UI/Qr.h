// QR codes drawn straight to the display (ricmoo/QRCode, byte mode, low error correction).
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

namespace Qr {
// Draws a QR code centred on (cx, cy), at most maxPx wide including a 2-module quiet zone.
// Returns false when the text is too long for a code that small.
bool draw(TFT_eSPI& g, const char* text, int cx, int cy, int maxPx, uint16_t dark, uint16_t light);
}  // namespace Qr
