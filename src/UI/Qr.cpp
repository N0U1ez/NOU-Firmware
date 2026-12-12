#include "UI/Qr.h"

#include <qrcode.h>
#include <string.h>

namespace Qr {

bool draw(TFT_eSPI& g, const char* text, int cx, int cy, int maxPx, uint16_t dark, uint16_t light) {
  QRCode qr;
  uint8_t buf[512];   // enough for version 10 (about 410 bytes)
  bool ok = false;
  for (uint8_t version = 2; version <= 10 && !ok; version++) {
    ok = qrcode_initText(&qr, buf, version, ECC_LOW, text) == 0;
  }
  if (!ok) return false;
  const int quiet = 2;
  const int modules = qr.size + 2 * quiet;
  const int scale = maxPx / modules;
  if (scale < 1) return false;
  const int px = modules * scale;
  const int x0 = cx - px / 2, y0 = cy - px / 2;
  g.fillRect(x0, y0, px, px, light);
  for (uint8_t y = 0; y < qr.size; y++) {
    for (uint8_t x = 0; x < qr.size; x++) {
      if (qrcode_getModule(&qr, x, y)) g.fillRect(x0 + (quiet + x) * scale, y0 + (quiet + y) * scale, scale, scale, dark);
    }
  }
  return true;
}

}  // namespace Qr
