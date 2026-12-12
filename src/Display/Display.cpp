#include "Display/Display.h"

#include <Arduino.h>

#include "Core/Board.h"
#include "Core/Log.h"

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
#error "NOU Firmware targets Arduino-ESP32 2.x (see platformio.ini); the LEDC API differs in 3.x."
#endif

namespace {
constexpr uint8_t kBacklightChannel = 0;
constexpr uint32_t kBacklightFreqHz = 5000;
constexpr uint8_t kBacklightBits = 8;
}  // namespace

Display::Display() : tft_(), spr_(&tft_), target_(&tft_) {}

bool Display::begin() {
  tft_.init();
  tft_.setRotation(Board::kDisplayRotation);
  tft_.fillScreen(TFT_BLACK);
  width_ = tft_.width();
  height_ = tft_.height();
  if (width_ != Board::kLcdWidth || height_ != Board::kLcdHeight) {
    LOGW("display", "unexpected size %dx%d (wanted %dx%d)", width_, height_, Board::kLcdWidth,
         Board::kLcdHeight);
  }
  initBacklight();
  allocateBuffer();
  return true;
}

void Display::initBacklight() {
  ledcSetup(kBacklightChannel, kBacklightFreqHz, kBacklightBits);
  ledcAttachPin(Board::kLcdBacklight, kBacklightChannel);
  ledcWrite(kBacklightChannel, 0);
  brightness_ = 0;
}

void Display::setBrightness(uint8_t percent) {
  if (percent > 100) percent = 100;
  brightness_ = percent;
  // Gamma-2 curve: perceived brightness then follows the slider roughly linearly.
  uint32_t duty = ((uint32_t)percent * percent * 255u + 5000u) / 10000u;
  if (percent > 0 && duty < 2) duty = 2;
  ledcWrite(kBacklightChannel, duty);
}

void Display::setFlipped(bool flipped) {
  // Rotations 1 and 3 are both landscape and differ by 180 degrees.
  tft_.setRotation(flipped ? (uint8_t)((Board::kDisplayRotation + 2) & 3) : Board::kDisplayRotation);
}

void Display::sleepPanel() {
  tft_.writecommand(0x28);  // display off
  tft_.writecommand(0x10);  // sleep in
}

void Display::allocateBuffer() {
  const size_t psramBefore = ESP.getFreePsram();
  const size_t heapBefore = ESP.getFreeHeap();
  spr_.setColorDepth(16);
  void* mem = spr_.createSprite(width_, height_);
  if (mem == nullptr) {
    buffered_ = false;
    target_ = &tft_;
    LOGE("display", "back buffer allocation failed: drawing directly (animations disabled)");
    return;
  }
  bufferBytes_ = (size_t)width_ * (size_t)height_ * 2u;
  const size_t psramAfter = ESP.getFreePsram();
  const size_t heapAfter = ESP.getFreeHeap();
  bufferInPsram_ = (psramBefore > psramAfter) && ((psramBefore - psramAfter) >= bufferBytes_ / 2);
  buffered_ = true;
  target_ = &spr_;
  LOGI("display", "back buffer %u bytes in %s (psram -%u, heap -%u)", (unsigned)bufferBytes_,
       bufferInPsram_ ? "PSRAM" : "internal RAM", (unsigned)(psramBefore - psramAfter),
       (unsigned)(heapBefore > heapAfter ? heapBefore - heapAfter : 0));
}

void Display::flush() {
  if (buffered_) spr_.pushSprite(0, 0);
}
