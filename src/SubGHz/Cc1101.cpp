#include "SubGHz/Cc1101.h"

#include <Arduino.h>
#include <SPI.h>
#include <esp_attr.h>
#include <math.h>

#include "Core/Board.h"
#include "Core/Log.h"
#include "Display/Display.h"

namespace Cc1101 {
namespace {

// strobes
constexpr uint8_t SRES = 0x30, SCAL = 0x33, SRX = 0x34, SIDLE = 0x36, SPWD = 0x39, SFRX = 0x3A;
// status registers (read with the burst bit)
constexpr uint8_t PARTNUM = 0x30, VERSION = 0x31, RSSI_REG = 0x34, MARCSTATE = 0x35;
// configuration registers
constexpr uint8_t IOCFG2 = 0x00, IOCFG0 = 0x02, FIFOTHR = 0x03, PKTCTRL1 = 0x07, PKTCTRL0 = 0x08, FSCTRL1 = 0x0B,
                  FREQ2 = 0x0D, FREQ1 = 0x0E, FREQ0 = 0x0F, MDMCFG4 = 0x10, MDMCFG3 = 0x11, MDMCFG2 = 0x12,
                  MDMCFG1 = 0x13, MDMCFG0 = 0x14, MCSM1 = 0x17, MCSM0 = 0x18;

constexpr double kXtalMHz = 26.0;
constexpr int kRing = 512;

bool gPresent = false;
bool gConfigured = false;
uint8_t gPart = 0xFF, gVersion = 0xFF;
float gFreq = 433.92f;
int gPath = 1;   // 0 = 315, 1 = 434, 2 = 868/915
bool gCaptureOpen = false;

volatile uint16_t gRing[kRing];
volatile uint16_t gHead = 0, gTail = 0;
volatile uint32_t gLastUs = 0;
volatile bool gOverflow = false;

SPISettings kSpi(4000000, MSBFIRST, SPI_MODE0);

SPIClass& bus() { return Display::spi(); }

void select() {
  digitalWrite(Board::kCc1101Cs, LOW);
  const uint32_t t0 = micros();
  while (digitalRead(Board::kSpiMiso) && (micros() - t0) < 5000) {
  }
}

void deselect() { digitalWrite(Board::kCc1101Cs, HIGH); }

uint8_t readByte(uint8_t header) {
  bus().beginTransaction(kSpi);
  select();
  bus().transfer(header);
  const uint8_t v = bus().transfer(0);
  deselect();
  bus().endTransaction();
  return v;
}

uint8_t readStatus(uint8_t reg) { return readByte((uint8_t)(reg | 0xC0)); }

void writeReg(uint8_t reg, uint8_t value) {
  bus().beginTransaction(kSpi);
  select();
  bus().transfer(reg);
  bus().transfer(value);
  deselect();
  bus().endTransaction();
}

void strobe(uint8_t cmd) {
  bus().beginTransaction(kSpi);
  select();
  bus().transfer(cmd);
  deselect();
  bus().endTransaction();
}

void selectPath(int path) {
  gPath = path;
  // SW1:1 SW0:0 = 315 MHz, SW1:1 SW0:1 = 434 MHz, SW1:0 SW0:1 = 868/915 MHz
  digitalWrite(Board::kCc1101Sw1, path == 2 ? LOW : HIGH);
  digitalWrite(Board::kCc1101Sw0, path == 0 ? LOW : HIGH);
}

bool inRange(float mhz) {
  return (mhz >= 300.0f && mhz <= 348.0f) || (mhz >= 387.0f && mhz <= 464.0f) || (mhz >= 779.0f && mhz <= 928.0f);
}

void configureOok() {
  // async serial OOK receiver: no sync word, no packet handling, raw demodulated data on GDO0
  writeReg(IOCFG2, 0x0D);
  writeReg(IOCFG0, 0x0D);
  writeReg(FIFOTHR, 0x47);
  writeReg(PKTCTRL1, 0x00);
  writeReg(PKTCTRL0, 0x32);   // asynchronous serial mode, infinite length
  writeReg(FSCTRL1, 0x06);
  writeReg(MDMCFG4, 0x86);    // ~200 kHz channel filter
  writeReg(MDMCFG3, 0xF8);
  writeReg(MDMCFG2, 0x30);    // OOK / ASK, no sync
  writeReg(MDMCFG1, 0x02);
  writeReg(MDMCFG0, 0xF8);
  writeReg(MCSM1, 0x30);
  writeReg(MCSM0, 0x18);      // calibrate when going from idle to RX
}

void IRAM_ATTR onEdge() {
  const uint32_t now = micros();
  uint32_t d = now - gLastUs;
  gLastUs = now;
  if (d > 65535) d = 65535;
  const uint16_t next = (uint16_t)((gHead + 1) & (kRing - 1));
  if (next == gTail) {
    gOverflow = true;
    return;
  }
  gRing[gHead] = (uint16_t)d;
  gHead = next;
}

}  // namespace

bool begin() {
  if (gPresent && gConfigured) return true;
  pinMode(Board::kCc1101Cs, OUTPUT);
  digitalWrite(Board::kCc1101Cs, HIGH);
  pinMode(Board::kCc1101Sw1, OUTPUT);
  pinMode(Board::kCc1101Sw0, OUTPUT);
  pinMode(Board::kCc1101Gdo0, INPUT);
  selectPath(gPath);
  // power-on reset sequence from the datasheet
  digitalWrite(Board::kCc1101Cs, HIGH);
  delayMicroseconds(5);
  digitalWrite(Board::kCc1101Cs, LOW);
  delayMicroseconds(10);
  digitalWrite(Board::kCc1101Cs, HIGH);
  delayMicroseconds(45);
  strobe(SRES);
  delay(5);
  gPart = readStatus(PARTNUM);
  gVersion = readStatus(VERSION);
  gPresent = gPart == 0x00 && gVersion != 0x00 && gVersion != 0xFF;
  LOGI("cc1101", "part 0x%02X version 0x%02X -> %s", gPart, gVersion, gPresent ? "present" : "NOT FOUND");
  if (!gPresent) return false;
  configureOok();
  gConfigured = true;
  return setFrequencyMHz(gFreq);
}

void end() {
  captureClose();
  if (gPresent) {
    strobe(SIDLE);
    strobe(SPWD);
  }
  gConfigured = false;
}

bool present() { return gPresent; }
uint8_t partNumber() { return gPart; }
uint8_t version() { return gVersion; }

bool setFrequencyMHz(float mhz) {
  if (!gPresent || !inRange(mhz)) return false;
  const bool reopen = gCaptureOpen;
  if (reopen) captureClose();
  strobe(SIDLE);
  selectPath(mhz < 350.0f ? 0 : (mhz < 500.0f ? 1 : 2));
  const uint32_t word = (uint32_t)(((double)mhz * 65536.0) / kXtalMHz + 0.5);
  writeReg(FREQ2, (uint8_t)((word >> 16) & 0xFF));
  writeReg(FREQ1, (uint8_t)((word >> 8) & 0xFF));
  writeReg(FREQ0, (uint8_t)(word & 0xFF));
  gFreq = mhz;
  startRx();
  if (reopen) captureOpen();
  return true;
}

float frequencyMHz() { return gFreq; }

const char* pathName() {
  static const char* const kNames[3] = {"315 MHz path", "434 MHz path", "868/915 MHz path"};
  return kNames[gPath];
}

void startRx() {
  if (!gPresent) return;
  strobe(SIDLE);
  strobe(SFRX);
  strobe(SRX);
  for (int i = 0; i < 20 && (readStatus(MARCSTATE) & 0x1F) != 0x0D; i++) delayMicroseconds(100);
}

void idle() {
  if (gPresent) strobe(SIDLE);
}

int rssiDbm() {
  if (!gPresent) return -127;
  const uint8_t raw = readStatus(RSSI_REG);
  const int dec = raw >= 128 ? (int)raw - 256 : (int)raw;
  return dec / 2 - 74;
}

uint8_t marcState() { return gPresent ? (uint8_t)(readStatus(MARCSTATE) & 0x1F) : 0xFF; }

const char* marcName(uint8_t s) {
  switch (s) {
    case 0x00: return "SLEEP";
    case 0x01: return "IDLE";
    case 0x0D: return "RX";
    case 0x0E: return "RX end";
    case 0x0F: return "RX rst";
    case 0x11: return "RX overflow";
    case 0x13: return "TX";
    default: return "other";
  }
}

void captureOpen() {
  if (gCaptureOpen || !gPresent) return;
  gHead = gTail = 0;
  gOverflow = false;
  gLastUs = micros();
  attachInterrupt(Board::kCc1101Gdo0, onEdge, CHANGE);
  gCaptureOpen = true;
}

void captureClose() {
  if (!gCaptureOpen) return;
  detachInterrupt(Board::kCc1101Gdo0);
  gCaptureOpen = false;
}

bool captureIsOpen() { return gCaptureOpen; }

bool captureOverflowed() {
  const bool o = gOverflow;
  gOverflow = false;
  return o;
}

size_t captureRead(uint16_t* out, size_t maxCount) {
  // Edges closer than 40 us are glitches: the level flips twice, so the glitch and the segment
  // after it are folded back into the previous segment.
  static bool absorb = false;
  size_t n = 0;
  while (gTail != gHead && n < maxCount) {
    const uint16_t d = gRing[gTail];
    gTail = (uint16_t)((gTail + 1) & (kRing - 1));
    if (absorb) {
      if (n > 0) out[n - 1] = (uint16_t)((uint32_t)out[n - 1] + d > 65535 ? 65535 : out[n - 1] + d);
      absorb = false;
      continue;
    }
    if (d < 40 && n > 0) {
      out[n - 1] = (uint16_t)((uint32_t)out[n - 1] + d > 65535 ? 65535 : out[n - 1] + d);
      absorb = true;
      continue;
    }
    out[n++] = d;
  }
  return n;
}

}  // namespace Cc1101
