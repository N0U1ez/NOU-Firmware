#include "Led/Led.h"

#include <Adafruit_NeoPixel.h>
#include <Arduino.h>
#include <math.h>
#include <new>

#include "Core/Board.h"
#include "Core/Util.h"
#include "Settings/Settings.h"

namespace Leds {
namespace {

Adafruit_NeoPixel* gStrip = nullptr;
uint8_t gMode = 0;
uint8_t gR = 0, gG = 140, gB = 255;
uint8_t gBright = 40;
bool gKeyFlash = false;
uint32_t gFlashUntil = 0;
uint32_t gLastFrame = 0;
bool gDirty = true;

void hsv(float h, float s, float v, uint8_t& r, uint8_t& g, uint8_t& b) {
  h = fmodf(h, 360.0f);
  if (h < 0) h += 360.0f;
  const float c = v * s, x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f)), m = v - c;
  float rr = 0, gg = 0, bb = 0;
  if (h < 60) { rr = c; gg = x; }
  else if (h < 120) { rr = x; gg = c; }
  else if (h < 180) { gg = c; bb = x; }
  else if (h < 240) { gg = x; bb = c; }
  else if (h < 300) { rr = x; bb = c; }
  else { rr = c; bb = x; }
  r = (uint8_t)((rr + m) * 255.0f);
  g = (uint8_t)((gg + m) * 255.0f);
  b = (uint8_t)((bb + m) * 255.0f);
}

void fill(uint8_t r, uint8_t g, uint8_t b) {
  for (int i = 0; i < Board::kLedCount; i++) gStrip->setPixelColor((uint16_t)i, Adafruit_NeoPixel::Color(r, g, b));
}

void render(uint32_t now) {
  if (!gStrip) return;
  if ((int32_t)(gFlashUntil - now) > 0) {
    fill(255, 255, 255);
    gStrip->show();
    gDirty = true;
    return;
  }
  switch (gMode) {
    case 1:
      if (!gDirty) return;
      fill(gR, gG, gB);
      break;
    case 2: {  // breathe: 12 % .. 100 %
      const float t = 0.5f + 0.5f * sinf((float)now / 700.0f);
      const float k = 0.12f + 0.88f * t;
      fill((uint8_t)(gR * k), (uint8_t)(gG * k), (uint8_t)(gB * k));
      break;
    }
    case 3:  // rainbow
      for (int i = 0; i < Board::kLedCount; i++) {
        uint8_t r, g, b;
        hsv((float)(now / 12) + (float)i * 360.0f / (float)Board::kLedCount, 1.0f, 1.0f, r, g, b);
        gStrip->setPixelColor((uint16_t)i, Adafruit_NeoPixel::Color(r, g, b));
      }
      break;
    case 4: {  // chase: a bright head with a fading tail
      const int head = (int)((now / 110) % (uint32_t)Board::kLedCount);
      for (int i = 0; i < Board::kLedCount; i++) {
        const int d = (head - i + Board::kLedCount) % Board::kLedCount;
        const float k = d == 0 ? 1.0f : (d < 4 ? 0.5f / (float)d : 0.03f);
        gStrip->setPixelColor((uint16_t)i, Adafruit_NeoPixel::Color((uint8_t)(gR * k), (uint8_t)(gG * k), (uint8_t)(gB * k)));
      }
      break;
    }
    default:
      if (!gDirty) return;
      gStrip->clear();
      break;
  }
  gStrip->show();
  gDirty = false;
}

}  // namespace

void begin() {
  if (gStrip) return;
  gStrip = new (std::nothrow) Adafruit_NeoPixel(Board::kLedCount, Board::kLedData, NEO_GRB + NEO_KHZ800);
  if (!gStrip) return;
  gStrip->begin();
  gStrip->setBrightness(gBright);
  gStrip->clear();
  gStrip->show();
}

void apply(const SettingsData& s, uint16_t accent565) {
  gMode = s.ledMode;
  gKeyFlash = s.ledKeyFlash != 0;
  if (s.ledFollow) {
    gR = (uint8_t)(((accent565 >> 11) & 31) * 255 / 31);
    gG = (uint8_t)(((accent565 >> 5) & 63) * 255 / 63);
    gB = (uint8_t)((accent565 & 31) * 255 / 31);
  } else {
    gR = s.ledR; gG = s.ledG; gB = s.ledB;
  }
  gBright = (uint8_t)clampi((int)s.ledBright * 128 / 100, 6, 128);
  if (gMode != 0 || gKeyFlash) begin();
  if (!gStrip) return;
  gStrip->setBrightness(gBright);
  gDirty = true;
  render(millis());
}

void tick(uint32_t now) {
  if (!gStrip || (now - gLastFrame) < 33) return;
  gLastFrame = now;
  if (gMode >= 2 || (int32_t)(gFlashUntil - now) > 0 || gDirty) render(now);
}

void flash() {
  if (!gKeyFlash || !gStrip) return;
  gFlashUntil = millis() + 70;
}

void off() {
  gMode = 0;
  gKeyFlash = false;
  gFlashUntil = 0;
  if (!gStrip) return;
  gStrip->clear();
  gStrip->show();
  gDirty = false;
}

}  // namespace Leds
