#include "UI/Icons.h"

#include <math.h>

#include "Core/Util.h"
#include "UI/Gfx.h"

namespace Icons {
namespace {
inline int R(float v) { return (int)lroundf(v); }
}  // namespace

void draw(TFT_eSPI& g, Icon id, int cx, int cy, int size, uint16_t fg, uint16_t fg2, uint16_t cut) {
  const float k = (float)size / 48.0f;  // icons are designed on a 48 x 48 grid
  const float x = (float)cx, y = (float)cy;

  switch (id) {
    case Icon::Wireless: {  // Wi-Fi: three arcs and a dot
      const float oy = 13 * k;
      for (int i = 0; i < 3; i++) {
        Gfx::arc(g, x, y + oy, (9.5f + 9.5f * i) * k, 4.4f * k, 45, 135, i == 2 ? fg2 : fg);
      }
      g.fillCircle(R(x), R(y + oy), maxi(2, R(3.3f * k)), fg2);
      break;
    }
    case Icon::SubGhz: {  // radio tower with waves
      const float ty = -9 * k;
      Gfx::thickLine(g, x, y + ty, x - 9 * k, y + 22 * k, 3.6f * k, fg);
      Gfx::thickLine(g, x, y + ty, x + 9 * k, y + 22 * k, 3.6f * k, fg);
      Gfx::thickLine(g, x - 5 * k, y + 12 * k, x + 5 * k, y + 12 * k, 3.0f * k, fg);
      g.fillCircle(R(x), R(y + ty), maxi(2, R(3.8f * k)), fg2);
      for (int i = 0; i < 2; i++) {
        const float r = (12 + 9 * i) * k;
        Gfx::arc(g, x, y + ty, r, 3.4f * k, 145, 215, fg2);
        Gfx::arc(g, x, y + ty, r, 3.4f * k, -35, 35, fg2);
      }
      break;
    }
    case Icon::Nfc: {  // contactless symbol
      const float ox = -17 * k;
      g.fillCircle(R(x + ox), R(y), maxi(2, R(3.6f * k)), fg2);
      for (int i = 0; i < 4; i++) {
        Gfx::arc(g, x + ox, y, (10 + 9 * i) * k, 3.8f * k, -38, 38, i < 2 ? fg2 : fg);
      }
      break;
    }
    case Icon::Infrared: {  // remote control emitting three beams
      Gfx::roundRect(g, R(x - 10 * k), R(y - 6 * k), R(20 * k), R(30 * k), R(6 * k), fg);
      const float bx[4] = {0, -4.5f, 4.5f, 0};
      const float by[4] = {2, 10, 10, 18};
      for (int i = 0; i < 4; i++) {
        g.fillCircle(R(x + bx[i] * k), R(y + by[i] * k), maxi(1, R(2.3f * k)), cut);
      }
      Gfx::thickLine(g, x, y - 10 * k, x, y - 22 * k, 3.4f * k, fg2);
      Gfx::thickLine(g, x - 6 * k, y - 9 * k, x - 14 * k, y - 18 * k, 3.4f * k, fg2);
      Gfx::thickLine(g, x + 6 * k, y - 9 * k, x + 14 * k, y - 18 * k, 3.4f * k, fg2);
      break;
    }
    case Icon::Apps: {  // 2 x 2 grid
      const float s = 17 * k, gap = 5 * k;
      const float x0 = x - s - gap / 2, y0 = y - s - gap / 2, x1 = x + gap / 2, y1 = y + gap / 2;
      const int rr = R(4 * k);
      Gfx::roundRect(g, R(x0), R(y0), R(s), R(s), rr, fg);
      Gfx::roundRect(g, R(x1), R(y0), R(s), R(s), rr, fg2);
      Gfx::roundRect(g, R(x0), R(y1), R(s), R(s), rr, fg2);
      Gfx::roundRect(g, R(x1), R(y1), R(s), R(s), rr, fg);
      break;
    }
    case Icon::Games: {  // game pad
      Gfx::roundRect(g, R(x - 22 * k), R(y - 12 * k), R(44 * k), R(27 * k), R(12 * k), fg);
      g.fillRect(R(x - 16 * k), R(y - 2 * k), maxi(2, R(10 * k)), maxi(2, R(4 * k)), cut);
      g.fillRect(R(x - 13 * k), R(y - 5 * k), maxi(2, R(4 * k)), maxi(2, R(10 * k)), cut);
      g.fillCircle(R(x + 9 * k), R(y + 2 * k), maxi(2, R(3.2f * k)), fg2);
      g.fillCircle(R(x + 16 * k), R(y - 3 * k), maxi(2, R(3.2f * k)), fg2);
      break;
    }
    case Icon::Files: {  // folder
      Gfx::roundRect(g, R(x - 22 * k), R(y - 18 * k), R(19 * k), R(11 * k), R(3 * k), fg2);
      Gfx::roundRect(g, R(x - 22 * k), R(y - 12 * k), R(44 * k), R(31 * k), R(5 * k), fg);
      break;
    }
    case Icon::Settings: {  // gear: 8 teeth, ring, hole
      for (int i = 0; i < 8; i++) {
        const float a = (float)i * Gfx::kPi / 4.0f;
        const float ca = cosf(a), sa = sinf(a);
        Gfx::thickLine(g, x + ca * 13 * k, y + sa * 13 * k, x + ca * 21.5f * k, y + sa * 21.5f * k,
                       7.5f * k, fg, false);
      }
      g.fillCircle(R(x), R(y), R(16.5f * k), fg);
      g.fillCircle(R(x), R(y), maxi(2, R(7 * k)), cut);
      break;
    }
    case Icon::About: {  // "i" in a circle
      g.fillCircle(R(x), R(y), R(22 * k), fg);
      g.fillCircle(R(x), R(y), R(17.5f * k), cut);
      g.fillCircle(R(x), R(y - 9 * k), maxi(2, R(3 * k)), fg2);
      Gfx::thickLine(g, x, y - 2 * k, x, y + 11 * k, 5 * k, fg2, false);
      break;
    }
    case Icon::Store: {  // download tray with an arrow
      Gfx::thickLine(g, x - 18 * k, y + 6 * k, x - 18 * k, y + 20 * k, 4 * k, fg);
      Gfx::thickLine(g, x - 18 * k, y + 20 * k, x + 18 * k, y + 20 * k, 4 * k, fg);
      Gfx::thickLine(g, x + 18 * k, y + 20 * k, x + 18 * k, y + 6 * k, 4 * k, fg);
      Gfx::thickLine(g, x, y - 20 * k, x, y + 8 * k, 5 * k, fg2);
      Gfx::thickLine(g, x - 10 * k, y - 2 * k, x, y + 9 * k, 5 * k, fg2);
      Gfx::thickLine(g, x + 10 * k, y - 2 * k, x, y + 9 * k, 5 * k, fg2);
      break;
    }
    case Icon::Power: {  // ring with a gap on top and a bar
      Gfx::arc(g, x, y + 3 * k, 16 * k, 5 * k, 118, 422, fg);
      Gfx::thickLine(g, x, y - 20 * k, x, y - 3 * k, 5 * k, fg2);
      break;
    }
    case Icon::Chevron: {
      Gfx::thickLine(g, x - 5 * k, y - 12 * k, x + 6 * k, y, 5 * k, fg);
      Gfx::thickLine(g, x + 6 * k, y, x - 5 * k, y + 12 * k, 5 * k, fg);
      break;
    }
    case Icon::Check: {
      Gfx::thickLine(g, x - 14 * k, y + 1 * k, x - 5 * k, y + 10 * k, 5.5f * k, fg);
      Gfx::thickLine(g, x - 5 * k, y + 10 * k, x + 14 * k, y - 10 * k, 5.5f * k, fg);
      break;
    }
    case Icon::Back: {
      Gfx::thickLine(g, x + 6 * k, y - 12 * k, x - 6 * k, y, 5 * k, fg);
      Gfx::thickLine(g, x - 6 * k, y, x + 6 * k, y + 12 * k, 5 * k, fg);
      break;
    }
  }
}

}  // namespace Icons
