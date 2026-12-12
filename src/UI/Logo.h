// The NOU monogram, built from geometric strokes (N, O, U) with an accent gradient.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

namespace Logo {
// Draws the logo centred on (cx, cy), `height` pixels tall.
// reveal: 0..1000 build-up animation (letters rise in one after another); 1000 = complete.
// bg: colour of the surface behind the logo (used for the counters of N, O and U).
void draw(TFT_eSPI& g, int cx, int cy, int height, int reveal, uint16_t bg);
}  // namespace Logo
