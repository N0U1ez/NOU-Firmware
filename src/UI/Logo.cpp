#include "UI/Logo.h"

#include <math.h>

#include "Core/Util.h"
#include "UI/Gfx.h"
#include "UI/Theme.h"

namespace Logo {
namespace {
inline int R(float v) { return (int)lroundf(v); }
}  // namespace

void draw(TFT_eSPI& g, int cx, int cy, int height, int reveal, uint16_t bg) {
  const Theme::Palette& p = Theme::pal();
  const float H = (float)height;
  const float s = H * 0.17f;  // stroke width
  const float wN = H * 0.80f, wO = H * 1.00f, wU = H * 0.80f, gap = H * 0.20f;
  const float total = wN + wO + wU + 2 * gap;
  const float top = (float)cy - H / 2;
  float x = (float)cx - total / 2;

  const uint16_t cols[3] = {p.accent, Theme::lerp565(p.accent, p.accent2, 128), p.accent2};
  const float widths[3] = {wN, wO, wU};
  const float p01 = clampf((float)reveal / 1000.0f, 0.0f, 1.0f);

  for (int i = 0; i < 3; i++) {
    const float t = clampf(p01 * 3.2f - (float)i * 0.9f, 0.0f, 1.0f);
    const float w = widths[i];
    if (t > 0.0f) {
      const uint16_t col = Theme::lerp565(bg, cols[i], (uint8_t)(t * 255.0f));
      const float y0 = top + (1.0f - t) * (H * 0.2f);
      if (i == 0) {  // N
        g.fillRect(R(x), R(y0), R(s), R(H), col);
        g.fillRect(R(x + w - s), R(y0), R(s), R(H), col);
        Gfx::thickLine(g, x + s * 0.5f, y0 + s * 0.8f, x + w - s * 0.5f, y0 + H - s * 0.8f,
                       s * 0.95f, col, false);
      } else if (i == 1) {  // O
        const int ox = R(x + w / 2), oy = R(y0 + H / 2);
        g.fillCircle(ox, oy, R(H / 2), col);
        g.fillCircle(ox, oy, R(H / 2 - s), bg);
      } else {  // U
        const float rr = w / 2;
        const int ux = R(x + rr), uy = R(y0 + H - rr);
        g.fillCircle(ux, uy, R(rr), col);
        g.fillCircle(ux, uy, R(rr - s), bg);
        g.fillRect(R(x), R(y0), R(w), R(H - rr), bg);  // clear the upper half of the circle
        g.fillRect(R(x), R(y0), R(s), R(H - rr), col);
        g.fillRect(R(x + w - s), R(y0), R(s), R(H - rr), col);
      }
    }
    x += w + gap;
  }

  // Signal underline: grows left to right, accent -> accent2.
  const float lineW = total * clampf(p01 * 1.4f - 0.2f, 0.0f, 1.0f);
  const int ly = R(top + H + H * 0.24f);
  const int lh = maxi(2, R(H * 0.06f));
  const int lx0 = R((float)cx - total / 2);
  for (int i = 0; i < R(lineW); i++) {
    const uint8_t t = (uint8_t)((i * 255) / maxi(1, R(total)));
    g.drawFastVLine(lx0 + i, ly, lh, Theme::lerp565(p.accent, p.accent2, t));
  }
}

}  // namespace Logo
