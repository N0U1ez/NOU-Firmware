// Display driver wrapper: ST7789V through TFT_eSPI, a full-frame back buffer
// (PSRAM when TFT_eSPI can use it) and LEDC backlight dimming.
//
// All UI code draws through g(), which is the back buffer when one exists and the
// panel itself otherwise, then calls flush(). Without a back buffer (allocation
// failed) drawing is direct and Display reports buffered() == false so the UI can
// switch its animations off instead of flickering.
#pragma once
#include <SPI.h>
#include <TFT_eSPI.h>
#include <stddef.h>
#include <stdint.h>

class Display {
 public:
  Display();

  // Initialises the panel, backlight PWM (starts at 0 %) and the back buffer.
  bool begin();

  TFT_eSPI& g() { return *target_; }
  void flush();

  int width() const { return width_; }
  int height() const { return height_; }

  void setBrightness(uint8_t percent);  // 0..100, perceptual curve
  void setFlipped(bool flipped);        // rotate the picture by 180 degrees
  uint8_t brightness() const { return brightness_; }

  // The LCD, SD card and CC1101 share one SPI bus. Everybody must use TFT_eSPI's SPIClass
  // (valid after begin()), always inside begin/endTransaction.
  static SPIClass& spi() { return TFT_eSPI::getSPIinstance(); }
  void sleepPanel();   // ST7789 sleep-in (used before shutdown)

  bool buffered() const { return buffered_; }
  bool bufferInPsram() const { return bufferInPsram_; }
  size_t bufferBytes() const { return bufferBytes_; }

 private:
  void initBacklight();
  void allocateBuffer();

  TFT_eSPI tft_;
  TFT_eSprite spr_;
  TFT_eSPI* target_;
  int width_ = 0;
  int height_ = 0;
  uint8_t brightness_ = 0;
  bool buffered_ = false;
  bool bufferInPsram_ = false;
  size_t bufferBytes_ = 0;
};
