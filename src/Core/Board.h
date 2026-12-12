// =============================================================================
//  Board.h - LILYGO T-Embed CC1101 Plus pin map and hardware constants.
//
//  Every value below is documented in docs/HARDWARE.md together with its source
//  (LILYGO GitHub README / wiki pin table, TI datasheet). Items that the sources
//  disagree on or that could not be checked on a real unit are marked UNVERIFIED.
//  Nothing in this file is guessed; if a value is unknown it says so.
// =============================================================================
#pragma once
#include <Arduino.h>
#include <driver/gpio.h>
#include <stdint.h>

namespace Board {

// ---- Shared SPI bus: LCD + SD card + CC1101 (+ nRF24 on the Plus) ------------
constexpr int kSpiSck  = 11;
constexpr int kSpiMosi = 9;
constexpr int kSpiMiso = 10;

// ---- Display: ST7789V 1.9" IPS, native 170x320, used in landscape 320x170 ----
constexpr int kLcdWidth  = 320;   // logical size after rotation
constexpr int kLcdHeight = 170;
constexpr int kLcdCs     = 41;
constexpr int kLcdDc     = 16;
constexpr int kLcdRst    = 40;    // UNVERIFIED: README says -1, wiki says 40 (see platformio.ini)
constexpr int kLcdBacklight = 21; // driven through LEDC by Display, active high
// TFT_eSPI rotation that gives landscape. LILYGO's LovyanGFX guide uses 3 for this
// board. UNVERIFIED on hardware: if the UI is upside down, change 3 -> 1.
constexpr uint8_t kDisplayRotation = 3;

// ---- Power -------------------------------------------------------------------
constexpr int kPowerEnable = 15;  // BOARD_PWR_EN: must be HIGH for the board's peripherals

// ---- Controls ----------------------------------------------------------------
constexpr int  kEncoderA   = 4;
constexpr int  kEncoderB   = 5;
constexpr int  kEncoderKey = 0;   // encoder push = BOOT button, active LOW
constexpr int  kSideKey    = 6;   // BOARD_USER_KEY, "back" key, active LOW (per Bruce-derived pin map)
// UNVERIFIED on hardware: quadrature transitions per mechanical detent. 2 matches the
// TWO03 latch mode LILYGO/Bruce use for this encoder; set to 4 if one click moves 2 items.
constexpr int  kEncoderCountsPerDetent = 2;
// UNVERIFIED on hardware: set true if turning clockwise moves the selection backwards.
constexpr bool kEncoderReverse = false;

// ---- I2C bus (fuel gauge, charger, NFC) ----------------------------------------
constexpr int     kI2cSda = 8;
constexpr int     kI2cScl = 18;
constexpr uint8_t kAddrPn532   = 0x24;
constexpr uint8_t kAddrBq27220 = 0x55;  // fuel gauge (battery %)
constexpr uint8_t kAddrBq25896 = 0x6B;  // charger

// ---- Peripherals used by later phases (documented here, unused in Phases 1-5) ----
constexpr int kSdCs       = 13;
constexpr int kCc1101Cs   = 12;
constexpr int kCc1101Gdo0 = 3;
constexpr int kCc1101Gdo2 = 38;
constexpr int kCc1101Sw1  = 47;   // RF path select: SW1:1 SW0:0 = 315 MHz,
constexpr int kCc1101Sw0  = 48;   //                 SW1:0 SW0:1 = 868/915 MHz, SW1:1 SW0:1 = 434 MHz
constexpr int kIrTx       = 2;    // BOARD_IR_EN, drives the IR LED (active high)
constexpr int kIrRx       = 1;
constexpr int kPn532Irq   = 17;
constexpr int kPn532Reset = 45;
constexpr int kLedData    = 14;   // WS2812 x8
constexpr int kLedCount   = 8;
constexpr int kNrfCs      = 44;   // Plus only: nRF24L01 module (not used by NOU)
constexpr int kNrfCe      = 43;

// Pins shared with the speaker / microphone (documented because GPIO40 appears twice):
constexpr int kSpkBclk = 46;
constexpr int kSpkLrck = 40;      // same GPIO as kLcdRst according to the wiki table
constexpr int kSpkDin  = 7;
constexpr int kMicClk  = 39;
constexpr int kMicData = 42;

// Parks every chip select high (and the nRF24 / IR LED off) so nothing on the shared SPI
// bus can answer while another device talks. Call before any SPI traffic.
inline void idlePins() {
  const int cs[] = {kLcdCs, kSdCs, kCc1101Cs, kNrfCs};
  for (int p : cs) {
    pinMode(p, OUTPUT);
    digitalWrite(p, HIGH);
  }
  pinMode(kNrfCe, OUTPUT);
  digitalWrite(kNrfCe, LOW);
  pinMode(kIrTx, OUTPUT);
  digitalWrite(kIrTx, LOW);
}

// After a wake from deep sleep the pins we froze for shutdown stay frozen until released.
inline void releaseHolds() {
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis((gpio_num_t)kPowerEnable);
  gpio_hold_dis((gpio_num_t)kLcdBacklight);
}

// Call once, first thing in setup(): keeps the board's peripheral rail enabled.
inline void powerOn() {
  pinMode(kPowerEnable, OUTPUT);
  digitalWrite(kPowerEnable, HIGH);
}

}  // namespace Board

// Compile-time cross-check against the TFT_eSPI macros passed from platformio.ini.
#if defined(TFT_CS)
static_assert(Board::kLcdCs == TFT_CS, "TFT_CS (platformio.ini) != Board::kLcdCs");
#endif
#if defined(TFT_DC)
static_assert(Board::kLcdDc == TFT_DC, "TFT_DC (platformio.ini) != Board::kLcdDc");
#endif
#if defined(TFT_RST)
static_assert(Board::kLcdRst == TFT_RST, "TFT_RST (platformio.ini) != Board::kLcdRst");
#endif
#if defined(TFT_SCLK)
static_assert(Board::kSpiSck == TFT_SCLK, "TFT_SCLK (platformio.ini) != Board::kSpiSck");
#endif
#if defined(TFT_MOSI)
static_assert(Board::kSpiMosi == TFT_MOSI, "TFT_MOSI (platformio.ini) != Board::kSpiMosi");
#endif
