#include "Core/Power.h"

#include <Wire.h>

#include "Core/Board.h"
#include "Core/Buses.h"

namespace {

constexpr uint8_t kRegVoltage = 0x08;
constexpr uint8_t kRegStateOfCharge = 0x2C;
constexpr uint32_t kPollIntervalMs = 3000;

bool readReg16(uint8_t reg, uint16_t& out) {
  Wire.beginTransmission(Board::kAddrBq27220);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;  // repeated start
  if (Wire.requestFrom((uint8_t)Board::kAddrBq27220, (uint8_t)2) != 2) return false;
  const uint8_t lo = (uint8_t)Wire.read();
  const uint8_t hi = (uint8_t)Wire.read();
  out = (uint16_t)((hi << 8) | lo);
  return true;
}

}  // namespace

bool Power::begin() {
  Buses::beginI2c();
  Wire.beginTransmission(Board::kAddrBq27220);
  present_ = (Wire.endTransmission() == 0);
  if (present_) poll();
  return present_;
}

bool Power::poll() {
  uint16_t soc = 0, mv = 0;
  const int newPercent = (readReg16(kRegStateOfCharge, soc) && soc <= 100) ? (int)soc : -1;
  const int newMv = (readReg16(kRegVoltage, mv) && mv >= 2500 && mv <= 4600) ? (int)mv : -1;
  const bool changed = (newPercent != percent_) || (newMv / 50 != millivolts_ / 50);
  percent_ = newPercent;
  millivolts_ = newMv;
  return changed;
}

bool Power::update(uint32_t nowMs) {
  if (!present_) return false;
  if (nowMs - lastPoll_ < kPollIntervalMs) return false;
  lastPoll_ = nowMs;
  return poll();
}
